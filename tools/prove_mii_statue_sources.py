#!/usr/bin/env python3
"""Forward-regenerate prepared Mii statue planes and bind them to stock receipts."""
import hashlib,json,tempfile
from pathlib import Path
from cook_retro_deluxe import ROOT, OUT, entries
from model_sources import visual_entry
import cook_course_mii_heads as heads
from devkitpro import tool

def sha(path):return hashlib.sha256(Path(path).read_bytes()).hexdigest()
def main():
    base=ROOT/'build/dx-feedback-11/provenance-phase9'
    heads.BASE=Path('assets/mii/course-portraits')
    manifest=heads.BASE/'statue-portraits.json'; data=json.loads(manifest.read_text()); stockpath=ROOT/'project/wii-stock-assets.json'; stock=json.loads(stockpath.read_text())
    courses={r['id']:r for r in stock['courses']}; rows=[]
    for entry in entries():
        if entry['key'] not in ('dx:88:0','dx:94:0','dx:96:0','dx:100:0'):continue
        receipt=ROOT/'build/rd-courses'/entry['content']/'receipt.json'; rd=json.loads(receipt.read_text()); s=courses[rd['stock_course']]
        if rd['asset_key']!=s['key'] or rd['archive_sha256']!=s['archive_sha256']:raise ValueError('stock receipt mismatch')
        archive=OUT/s['archive']
        if sha(archive)!=s['archive_sha256']:raise ValueError('stock archive hash mismatch')
        course={'key':s['key'],'id':s['id']}; item=next(r for r in data['statues'] if r['course']==s['key']); listing=OUT/'models'/(entry['content']+'_visuals.list')
        for name,value in item['sourceHashes'].items():
            if sha(ROOT/'build/dx-feedback-11/provenance-phase8/recovered'/s['key']/'input'/name)!=value:raise ValueError('source material mismatch')
        with tempfile.TemporaryDirectory() as temp:
            output=Path(temp); results=heads.cook(course,output)
            for line in results:
                resource,model,mesh,bank=visual_entry(line); i=int(model.split('_')[1]); image=next(z for z in item['images'] if z['index']==i); png=heads.BASE/image['image']; mh=sha(output/'models'/(mesh+'.gmdl')); th=sha(output/'textures'/(mesh+'.t3x'))
                if visual_entry(line) not in [visual_entry(x) for x in listing.read_text().splitlines() if x.strip()]:raise ValueError('list mismatch')
                if not any(o['resource']==resource and o['model']==model and o['gmdl']==mesh and o['bank']==bank for o in rd['objects']):raise ValueError('receipt object mismatch')
                if (mh,th)!=(rd['reused_wii_payloads']['models/'+mesh+'.gmdl'],rd['reused_wii_payloads']['textures/'+mesh+'.t3x']):raise ValueError('forward hash mismatch')
                rows.append(dict(key=entry['key'],content=entry['content'],mesh=mesh,resource=resource,model=model,index=i,asset_key=s['key'],stock_id=s['id'],archive=str(archive),archive_sha256=sha(archive),image=str(png),image_sha256=sha(png),listing=str(listing),listing_sha256=sha(listing),receipt=str(receipt),receipt_sha256=sha(receipt),mesh_sha256=mh,texture_sha256=th,source_hashes=item['sourceHashes']))
    result=dict(version=1,manifest=str(manifest),manifest_sha256=sha(manifest),stock_manifest_sha256=sha(stockpath),generator_sha256=sha(Path(heads.__file__)),tex3ds_sha256=sha(tool('tex3ds')),proofs=rows)
    (base/'procedural-proof-index.json').write_text(json.dumps(result,indent=2)+'\n');print('PASS',len(rows),'forward-generated hashes')
if __name__=='__main__':main()
