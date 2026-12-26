"""Prepared statue proof is separate from GX and rejects altered bindings."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from audit_rd_compatibility import load_procedural_proofs,proven_procedural_source,source_folder
from cook_retro_deluxe import entries
proofs=load_procedural_proofs();e={x['key']:x for x in entries()};key=('dx:88:0','mii_statue_08_0');entry=e[key[0]]
r=proven_procedural_source(entry,key[1],proofs);assert r and r['status']=='procedural-source-review' and r['renderingAcceptance']=='pending'
for field,value in [('image_sha256','0'*64),('mesh_sha256','0'*64),('texture_sha256','0'*64),('model','face_1'),('archive_sha256','0'*64),('listing_sha256','0'*64),('index',1)]:
 row=dict(proofs[key]);row[field]=value
 assert proven_procedural_source(entry,key[1],{key:row}) is None,field
assert proven_procedural_source(entry,'unknown_mii',proofs) is None
assert source_folder('unknown_mii',entry,{}, {}) is None
print('PASS procedural proof, pending status and mismatches')
