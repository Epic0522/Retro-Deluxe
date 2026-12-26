"""Check original archive, current archive and authored mesh identity bindings."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from audit_rd_compatibility import load_shared_proofs,proven_shared_folder
from cook_retro_deluxe import entries
proofs=load_shared_proofs(); entries_by_key={e['key']:e for e in entries()}
key=('bt:0:0','obj1242_itembox__itembox_000')
entry=entries_by_key[key[0]]
assert proven_shared_folder(entry,key[1],proofs)
for field,value in [('resource','wrong'),('model','wrong'),('archive_sha256','0'*64),('old_archive_sha256','0'*64),('brres_sha256','0'*64),('listing_sha256','0'*64),('old_receipt_sha256','0'*64),('model_json_sha256','0'*64)]:
 row=dict(proofs[key]); row[field]=value
 assert proven_shared_folder(entry,key[1],{key:row}) is None,field
print('PASS shared source proof and provenance mismatch rejection')
