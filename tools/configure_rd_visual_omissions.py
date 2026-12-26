#!/usr/bin/env python3
"""Source-pinned inventory of requested static-water decorations/highlights."""
from pathlib import Path
import json,hashlib
ROOT=Path(__file__).resolve().parents[1]
def main():
 catalog=json.loads((ROOT/'project/deluxe-official-catalog.json').read_text());entries=[e for c in catalog['categories']for e in c['entries']];active={'rd_'+e['key'].replace(':','_'):e for e in entries};rows=[];objects=[]
 for content,e in active.items():
  if 'stock_course'in e:continue
  receipt=ROOT/'sd-card/3ds/rd-3ds/models'/(content+'-receipt.json')
  if receipt.exists():
   cooked=json.loads(receipt.read_text())
   for s in cooked['materials']:
    r=s.get('reflection')or{};secondary=s.get('secondary',-1);texture=cooked['textures'][secondary]['source']if secondary>=0 else''
    if r.get('mode')==11 and texture in ['ef_prj_glow','ef_glow','ef_waterlight_alb']:
     rows.append(dict(content=content,material=s['material'],secondaryTexture=texture,sourceSHA256=hashlib.sha256(receipt.read_bytes()).hexdigest()))
  receipt=ROOT/'build/rd-courses'/content/'receipt.json'
  if not receipt.exists():continue
  for o in json.loads(receipt.read_text()).get('objects',[]):
   prefix=o['gmdl'].rsplit('_',1)[0];p=ROOT/'sd-card/3ds/rd-3ds/models'/(prefix+'-receipt.json')
   if o['resource']!='sun'or not p.exists():continue
   model=json.loads(p.read_text())
   if [t['source']for t in model['textures']]==['CmnWaterCurrent1']:
    objects.append(dict(content=content,resource=o['resource'],model=o['model'],mesh=o['gmdl'],sourceSHA256=hashlib.sha256(p.read_bytes()).hexdigest()))
 courses=sorted({r['content']for r in rows});policy=dict(reason='Dad requested deletion of all matching ugly static projected water highlights and water-current sun decorations; preserve base waves/opacity/edges',nativeStock32Excluded=True,courses=courses,materials=rows,objects=objects)
 (ROOT/'project/rd-static-water-omissions.json').write_text(json.dumps(policy,indent=2)+'\n')
 h=['#pragma once','#include <cstdint>','#include <cstring>','namespace mkw::visualFeedback {','inline constexpr uint32_t NoProjectedGlow=0x80000000u;','inline bool removeProjectedGlow(const char* content){',' static constexpr const char* keys[]={'+','.join(json.dumps(c) for c in courses)+'};',' for(const char* key:keys)if(!std::strcmp(key,content))return true;return false;','}','inline bool omitWaterDecoration(const char* content,const char* resource,const char* name){',' if(std::strcmp(resource,"sun")||std::strcmp(name,"sun"))return false;',' return '+ '||'.join('!std::strcmp(content,'+json.dumps(o['content'])+')'for o in objects)+';','}','}']
 (ROOT/'include/mkw/rd_visual_feedback.hpp').write_text('\n'.join(h)+'\n')
 print('PASS static-water policy:',len(courses),'nonstock courses/',len(rows),'source material shapes;',len(objects),'independent decorations; native32 excluded')
if __name__=='__main__':main()
