#!/usr/bin/env python3
"""Stage proven RD Mii objects without publishing or touching course assets."""
import argparse, hashlib, json
from pathlib import Path
from cook_retro_deluxe import ROOT, OUT, MII_LIBRARY, entries, apply_mii_library, mii_signature

def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--output',type=Path,required=True,help='New independent staging directory')
    p.add_argument('--keys',nargs='+',default=['all'],help='RD content keys or all')
    a=p.parse_args();data=json.loads(MII_LIBRARY.read_text());available=sorted({r['course'] for r in data['textures']})
    keys=available if a.keys==['all'] else a.keys
    if len(set(keys))!=len(keys) or not set(keys)<=set(available):raise ValueError('Unknown or duplicate proven Mii course')
    table={e['content']:e for e in entries()};stage=a.output.resolve();stage.mkdir(parents=True,exist_ok=False);report=[]
    for key in keys:
        receipt=ROOT/'build/rd-courses'/key/'receipt.json';receipt_hash=sha(receipt);previous=json.loads(receipt.read_text());output=stage/key/'output';work=stage/key/'work'
        visuals=OUT/'models'/(key+'_visuals.list');visuals_hash=sha(visuals)
        expected_rows=[[str(row[field]) for field in ('resource','model','gmdl','bank')] for row in previous['objects']]
        if [line.split() for line in visuals.read_text().splitlines()]!=expected_rows:raise ValueError('Existing visuals do not match receipt: '+key)
        dependencies=[ROOT/'build/export_brres.mjs',ROOT/'tools/cook_retro_deluxe.py',ROOT/'tools/cook_model.py',ROOT/'tools/cook_course_objects.py',ROOT/'tools/course_mii_textures.py',Path(__file__)]
        dependency_hashes={str(f):sha(f) for f in dependencies}
        output.mkdir(parents=True)
        result=apply_mii_library(table[key],previous,output,work)
        expected=mii_signature(key)
        if result['mii_signature']!=expected or sha(receipt)!=receipt_hash or sha(visuals)!=visuals_hash or any(sha(Path(f))!=digest for f,digest in dependency_hashes.items()):raise ValueError('Mii inputs changed during stage')
        files={str(f.relative_to(output)):sha(f) for f in sorted(output.rglob('*')) if f.is_file()}
        if not files:raise ValueError('Empty staged Mii output')
        job={'course':key,'sourceReceipt':str(receipt),'sourceReceiptSha256':receipt_hash,'sourceVisuals':str(visuals),'sourceVisualsSha256':visuals_hash,'miiSignature':expected,'librarySha256':sha(MII_LIBRARY),'dependencies':dependency_hashes,'files':files,'applied':False}
        (stage/key/'receipt.json').write_text(json.dumps(result,indent=2)+'\n')
        (stage/key/'stage.json').write_text(json.dumps(job,indent=2)+'\n')
        report.append(job);print('STAGED',key,len(files),'files',flush=True)
    (stage/'summary.json').write_text(json.dumps({'applied':False,'jobs':report},indent=2)+'\n')

if __name__=='__main__':main()
