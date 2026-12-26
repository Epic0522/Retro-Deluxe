#!/usr/bin/env python3
"""Export existing DX map_model; camera helpers cannot overwrite mesh matrices."""
import sys,json,subprocess,hashlib,concurrent.futures
from pathlib import Path
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tools'))
from cook_retro_deluxe import entries
W=R/'build/rd-art-overview';E=W/'exports';E.mkdir(exist_ok=True,parents=True)
# Isolated static-map parser recipe; never changes the production exporter.
base=(R/'build/export_brres.mjs').read_text()
old='assert(id > 0);\n    parentNodeId = (entryOffs + toParentNode - baseOffs) / 208;'
assert base.count(old)==1
base=base.replace(old,'if (id > 0) parentNodeId = (entryOffs + toParentNode - baseOffs) / 208;')
needle='var archive = parse(new ArrayBufferSlice(data.buffer, data.byteOffset, data.byteLength));'
assert base.count(needle)==1
base=base.replace(needle,needle+'\nfor (const model of archive.mdl0) model.sceneGraph.nodeTreeOps=model.sceneGraph.nodeTreeOps.filter(op=>op.op!==2 || ![\"posLD\",\"posRU\"].includes(model.nodes[op.nodeId].name));\n')
base=base.replace('t: [n.forwardBindPose[12], n.forwardBindPose[13], n.forwardBindPose[14]]','t: poseMetadata.models.get(m.name).nodes.get(n.name).translation')
(W/'export_brres.snapshot.mjs').write_text(base)

EXPORT_SHA=hashlib.sha256((W/'export_brres.snapshot.mjs').read_bytes()).hexdigest()
def run(e):
 src=R/'assets/courses'/e['content']/'map_model.brres';out=E/e['content'];sha=hashlib.sha256(src.read_bytes()).hexdigest();stamp=out/'source.json'
 if not stamp.exists() or json.loads(stamp.read_text())['sha256']!=sha or json.loads(stamp.read_text()).get('exporter_sha256')!=EXPORT_SHA:
  p=subprocess.run(['node',str(W/'export_brres.snapshot.mjs'),str(src),str(out)],capture_output=True,text=True)
  if p.returncode:raise RuntimeError(e['key']+p.stderr)
  info=json.loads(p.stdout);stamp.write_text(json.dumps(dict(source=str(src),sha256=sha,exporter_sha256=EXPORT_SHA,info=info),indent=2))
 d=json.loads((out/'model.json').read_text());info=json.loads(stamp.read_text());return dict(key=e['key'],content=e['content'],index=e['asset_index'],cup_index=e['cup_index'],source=info['source'],sha256=sha,info=info['info'],textures=len(d['textures']),limitations=d['limitations'])
es=[e for e in entries() if e['category']=='dx']
with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:rows=list(pool.map(run,es))
(W/'source-inventory.json').write_text(json.dumps(rows,indent=2))
from collections import Counter
print('Exported',len(rows),'map models; textures',dict(Counter(r['textures'] for r in rows)));print('limitations',[(r['key'],r['limitations']) for r in rows if r['limitations']][:15])
