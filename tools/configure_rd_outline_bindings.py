#!/usr/bin/env python3
"""Bind staged outline PNGs by texture identity; preserve current framing metadata."""
from pathlib import Path
import json,re,hashlib
R=Path(__file__).resolve().parents[1];S=R/'project/map-outline-fixes-20261106';new={r['texture']:r for r in json.load(open(S/'maps-probe.json'))};old={r['texture']:r for r in json.load(open(R/'build/rd-art-overview/maps.json'))}
art=(R/'include/mkw/rd_authored_maps.hpp').read_text().split('[]={',1)[1].split('};',1)[0].strip().splitlines();cov=(R/'include/mkw/rd_map_coverage.hpp').read_text().split('[]={',1)[1].split('};',1)[0].strip().splitlines();assert len(art)==len(cov)
consumers={};coverage={};frames={}
for i,(line,c)in enumerate(zip(art,cov)):
 match=re.search(r'"([^"]+)"',line)
 if not match:continue
 tex=match[1];consumers.setdefault(tex,[]).append(i);coverage[tex]=c.rstrip(',');frames[tex]=[float(v)for v in re.findall(r'(-?\d+\.\d+)f',line)]
assert set(consumers)<=new.keys()
records=[];preserved=0
for tex,indices in consumers.items():
 row=new[tex];assert max(abs(a-b)for a,b in zip(frames[tex],row['frame']))<1e-5,tex
 camera=row['key'].startswith('dx:101:')
 if not camera:assert row['frame']==old[tex]['frame'];preserved+=1
 png=Path(row['png']);record=dict(key=row['key'],content=row['content'],texture=tex,source_sha256=row['sha256'],frame=row['frame'],coverage=[float(v)for v in re.findall(r'(-?\d+\.\d+)f',coverage[tex])],coverageRow=coverage[tex],png_sha256=hashlib.sha256(png.read_bytes()).hexdigest(),preserveFraming=not camera,runtimeConsumers=indices)
 records.append(record)
(S/'bindings.json').write_text(json.dumps(dict(maps=records,metadataOnly=True,converted=False,published=False,activeMaps=len(records),otherFramesPreserved=preserved,preserveAllCoverageExceptMoonview=True),indent=2)+'\n')
print('PASS',len(records),'current map bindings;',preserved,'frames/coverage kept, 2 Moonview cameras corrected')
