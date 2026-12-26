#!/usr/bin/env python3
"""Apply Dad's seven category rules to catalog/source metadata only. No build."""
from pathlib import Path
import collections,hashlib,json,re

ROOT=Path(__file__).resolve().parents[1]
POLICY='project/rd-variant-category-policy-20261106.json'
SEASONS=['Spring','Summer','Autumn','Winter']
SEASON_KEYS=['dx:142:4','dx:142:0','dx:142:2','dx:142:3']
LAP_KEYS={'dx:6:1','dx:11:1','dx:39:1','dx:57:1','dx:73:1','dx:190:1'}
GAME_HD=re.compile(r'^(?:MK7|MK8|MK8DX|MKT|MKDS|MKW|HD|3DS|Wii|SW|Switch)$',re.I)
def read(path):return json.loads(path.read_text())
def write(path,value):path.write_text(json.dumps(value,ensure_ascii=False,indent=2)+'\n')
def ordered(catalog):
    rows=[e for c in catalog['categories']for e in c['entries']]
    return [e for e in rows if not e['variant']]+[e for e in rows if e['variant']]
def is_original(entry):return entry.get('variant_label','')in {'Original','Original2'}
def classify(family,entry):
    live=[e for e in family if e.get('selectable',True)]
    if entry['index']==142:return 7,'Animal Crossing: all four seasons in all three categories'
    if len(live)==1 and entry.get('selectable',True):return 7,'Rule7: only one selectable version in the family'
    if is_original(entry):return 1,'Original identity retained'
    if entry['key']in LAP_KEYS:return 4,'Rule6: lap-only alternate'
    if entry['key']=='dx:127:0':return 4,'Rule3: Alt Route, Alts only'
    if entry.get('variant_label','').casefold()=='remake':return 2,'Rules1/4: explicit Remake label'
    alternatives=[e for e in live if not is_original(e)]
    if len(alternatives)==1 and GAME_HD.fullmatch(entry.get('variant_label','')):
        return 6,'Rule5: sole non-Original version, game/HD suffix'
    return 4,'Rules1/4: other alternate, including additional game versions/routes'

def main():
    path=ROOT/'project/deluxe-official-catalog.json';catalog=read(path);before=ordered(catalog);oldkeys=[e['key']for e in before]
    oldfields={e['key']:dict(e)for e in before}
    races=next(c for c in catalog['categories']if c['category']=='dx')
    retired=[e for e in races['entries']if e['key']=='dx:142:1']
    members={e['key']:e for e in races['entries']}
    assert all(k in members for k in SEASON_KEYS)
    for variant,(key,label)in enumerate(zip(SEASON_KEYS,SEASONS)):
        e=members[key];e.update(variant=variant,variant_label=label,variant_type=7,
            display_name=e['family_name']+' ('+label+')',name=e['family_name']if not variant else e['family_name']+' ('+label+')')
    route=members['dx:127:0'];route.update(variant_label='Alt Route',display_name=route['family_name']+' (Alt Route)',name=route['family_name'])
    # Replace the family's former positions in place. Runtime primaries remain
    # ordered by cup/index; the seasonal source keys and assets never change.
    season=iter(members[k]for k in SEASON_KEYS);used=0;updated=[]
    for e in races['entries']:
        if e['index']==142:
            if used<4:updated.append(next(season));used+=1
        else:updated.append(e)
    assert used==4
    races['entries']=updated
    races['variants']=sum(bool(e['variant'])for e in updated)
    decisions=[]
    for index in range(204):
        family=[e for e in updated if e['index']==index]
        for e in family:
            kind,reason=classify(family,e);e['variant_type']=kind
            if e.get('selectable',True)and sum(row.get('selectable',True)for row in family)==1:e['display_name']=e['family_name']
            decisions.append(dict(key=e['key'],label=e['variant_label'],before=oldfields[e['key']]['variant_type'],after=kind,reason=reason))
    catalog['variant_classification_policy']=POLICY
    catalog['single_style_display_policy']='Only one selectable style: show family name without a version suffix; retain variant labels for identity/classification metadata'
    catalog['season_presentation_policy']={'family':142,'order':SEASONS,'keys':SEASON_KEYS,'default':'dx:142:4','type':7,'removed':'dx:142:1','resourcesAndMusicRetainedBySourceKey':True}
    catalog['city_route_policy'].update(routeCategories=4,independentOfVariantMask=False)
    write(path,catalog);after=ordered(catalog);keys=[e['key']for e in after];current={e['key']:e for e in after}
    assert len(keys)==len(oldkeys)-len(retired) and 'dx:142:1'not in keys
    for name in ['rd_map_assets.hpp','rd_authored_maps.hpp','rd_map_coverage.hpp']:
        p=ROOT/'include/mkw'/name;lines=p.read_text().splitlines();rows=[s for s in lines if s.startswith('{')];assert len(rows)==len(oldkeys)
        lookup=dict(zip(oldkeys,rows));newrows=iter(lookup[k]for k in keys);out=[]
        for line in lines:
            if line.startswith('{'):
                try:out.append(next(newrows).rstrip(',')+',')
                except StopIteration:pass
            else:out.append(line)
        p.write_text('\n'.join(out)+'\n')
    p=ROOT/'include/mkw/race_intro_layout.hpp';s=p.read_text();s=re.sub(r'(IntroCourseNames\[\]\s*=\s*\{).*?(\};)',lambda m:m[1]+','.join(json.dumps(e.get('display_name',e['name']))for e in after)+m[2],s,flags=re.S);p.write_text(s)
    p=ROOT/'build/rd-art-overview/bindings.json';d=read(p);d['maps']=[e for e in d['maps']if e['key']in current]
    for e in d['maps']:e['index']=keys.index(e['key'])
    write(p,d)
    p=ROOT/'project/dx81-primary-policy.json';d=read(p);d.update(after_count=len(keys),active_keys=keys,active_legacy_indices=[e['legacy_index']for e in after],
        old_to_new=[keys.index(k)if k in current else -1 for k in d['legacy_keys']],old_selection_variants=[current[k]['variant']if k in current else 0 for k in d['legacy_keys']])
    d['manual_removed_versions']=sorted(set(d['manual_removed_versions'])|{'dx:142:1'})
    d['rules']=[s for s in d['rules']if s!='Original+Remake pair: Remake mask=6']
    if 'Category masks follow '+POLICY not in d['rules']:d['rules'].append('Category masks follow '+POLICY)
    d['manual_variant_category_policy']=POLICY;d['season_presentation_policy']=catalog['season_presentation_policy'];write(p,d)
    p=ROOT/'project/rd-course-menu-edits-20261106.json';plan=read(p)
    for e in retired:
        if e['key']not in plan['removedKeys']:plan['removedKeys'].append(e['key']);plan['removedSourceEntries'].append(e)
    plan['removedKeys'].sort();plan.update(remaining=len(keys),remainingRaces=len(updated),selectableRaces=sum(e.get('selectable',True)for e in updated),selectableTotal=sum(e.get('selectable',True)for e in after),newKeys=keys)
    plan['removedRuntimeIndices']=[i for i,k in enumerate(plan['previousCompactKeys'])if k in plan['removedKeys']]
    plan['variantCategoryPolicy']=POLICY;plan['seasonPresentation']=catalog['season_presentation_policy']
    plan['extraCaptionKeys']=list(dict.fromkeys(plan.get('extraCaptionKeys',[])+['dx:127:0']+SEASON_KEYS))
    plan.setdefault('captionRenames',{}).update({'Wii U Shy Guy Falls (Remake)':'Wii U Shy Guy Falls (Alt Route)','Wii U Animal Crossing (Original)':'Wii U Animal Crossing (Summer)'})
    plan['pendingResourcePublication']['excludeCoursePacks']=['packs/rd_'+k.replace(':','_')+'.pak'for k in plan['removedKeys']]
    write(p,plan)
    # Retire only keyed definitions, leaving every retained parameter intact.
    for name in ['course_lighting.hpp','course_bloom.hpp','course_bloom_banks.hpp','course_dof.hpp','rd_music_gain.hpp']:
        p=ROOT/'include/mkw'/name;p.write_text(''.join(s for s in p.read_text().splitlines(keepends=True)if '"rd_dx_142_1"'not in s and '"Race/Course/rd_dx_142_1.szs"'not in s))
    p=ROOT/'include/mkw/rd_visual_feedback.hpp';s=p.read_text();s=re.sub(r'"rd_dx_142_1",?', '',s);s=s.replace(',};','};');p.write_text(s)
    for name in ['rd-static-water-omissions.json','rd-water-surfaces.json']:
        p=ROOT/'project'/name;d=read(p)
        if isinstance(d['courses'],list):d['courses']=[s for s in d['courses']if s!='rd_dx_142_1']
        else:d['courses'].pop('rd_dx_142_1',None)
        for field in ['materials','objects']:
            if isinstance(d.get(field),list):d[field]=[e for e in d[field]if e.get('content')!='rd_dx_142_1']
        write(p,d)
    p=ROOT/'project/rd-music-loudness.json';d=read(p);d['rows']=[e for e in d['rows']if e['key']!='dx:142:1'];d['nonstockVersions']=len({e['key']for e in d['rows']});d['catalogSha256']=hashlib.sha256(path.read_bytes()).hexdigest();write(p,d)
    p=ROOT/'include/mkw/rd_menu_labels.inc';s=p.read_text();s=''.join(line for line in s.splitlines(keepends=True)if '"Wii U Animal Crossing (Original2)"'not in line);p.write_text(s)
    rules=['Original labels retain Original category unless the family has only one selectable version',
        'Explicit Remake labels: Remake only; other extra versions: Alts',
        'Animal Crossing: delete Original2; existing Original becomes Summer; Spring/Summer/Autumn/Winter, all type7',
        'Shy Guy Falls former Remake becomes Alt Route, Alts only',
        'Only one non-Original alternate with a game/HD suffix: Remake and Alts',
        'Lap-only versions: Alts only','Only one selectable version in the whole family: all three categories']
    write(ROOT/POLICY,dict(schema=1,rules=rules,sourceKeysStable=True,noBuild=True,singleVersionMeaning='one selectable version in the entire family; Original plus one alternate follows rule5',
        singleStyleDisplayName='family name only, no variant suffix',singleStyleNameKeys=[e['key']for e in updated if e.get('selectable',True)and sum(row.get('selectable',True)for row in updated if row['index']==e['index'])==1],
        seasons=catalog['season_presentation_policy'],cityRoutes='Alts with original route labels/order retained; no category bypass',decisions=decisions))
    print(len(keys),'source entries; category changes',sum(e['before']!=e['after']for e in decisions),'single families',sum(len([e for e in updated if e['index']==i and e.get('selectable',True)])==1 for i in range(204)))
    print('Masks',dict(collections.Counter(e['variant_type']for e in updated)))

if __name__=='__main__':main()
