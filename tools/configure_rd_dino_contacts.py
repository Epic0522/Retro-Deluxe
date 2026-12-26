#!/usr/bin/env python3
"""Scoped Dino Original/Alt1 native KMP collision and footfall timing overrides.

Source Steam creates on delay+2; repeat340+32+2 equals the374-frame
monte_a wait clip. Contacts are measured from the original cooked foot meshes.
Original KMPs are read-only; all non-target bytes are preserved.
"""
from pathlib import Path
import hashlib,json,struct
ROOT=Path(__file__).resolve().parents[1]
def main():
 rows=[]
 for variant in [0,1]:
  key=f'rd_dx_69_{variant}';source=ROOT/'assets/courses'/key/'course.kmp';original=source.read_bytes();d=bytearray(original);h=struct.unpack_from('>H',d,10)[0];count=struct.unpack_from('>H',d,8)[0];edits=[]
  for i in range(count):
   section=h+struct.unpack_from('>I',d,16+i*4)[0]
   if d[section:section+4]!=b'GOBJ':continue
   n=struct.unpack_from('>H',d,section+4)[0]
   for idx in range(n):
    at=section+8+idx*60;id=struct.unpack_from('>H',d,at)[0]
    if id==0x219:
     field=at+42+7*2;assert struct.unpack_from('>H',d,field)[0]==0;struct.pack_into('>H',d,field,0x4443);edits.append(dict(index=idx,offset=field,kind='DemoCol source KCL drivable',value=0x4443))
    if id==0x183:
     # Existing positions71..74 correspond to armR2,armL2,legR2,legL2.
     land={71:184,72:279,73:0,74:89}[idx];delay=(land-2)%374;field=at+42+2;assert struct.unpack_from('>2H',d,at+46)==(340,32);old=struct.unpack_from('>H',d,field)[0];struct.pack_into('>H',d,field,delay);edits.append(dict(index=idx,offset=field,kind='Steam begins at foot contact',old=old,value=delay,contactFrame=land))
  assert len(edits)==5;allowed={a for e in edits for a in [e['offset'],e['offset']+1]};assert all(a in allowed for a,(x,y)in enumerate(zip(original,d))if x!=y)
  out=ROOT/'project/course-overrides'/key/'course.kmp';out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(d);r=dict(source=str(source.relative_to(ROOT)),sourceSHA256=hashlib.sha256(original).hexdigest(),outputSHA256=hashlib.sha256(d).hexdigest(),cycleFrames=374,edits=edits,allOtherBytesPreserved=True);(out.parent/'dino-contacts.json').write_text(json.dumps(r,indent=2)+'\n');rows.append(r)
 print('PASS two scoped Dino KMP overrides',json.dumps(rows),flush=True)
if __name__=='__main__':main()
