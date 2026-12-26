#!/usr/bin/env python3
"""Opt-in, stage-only compatibility lift for Shy Guy Falls Original scenery."""
import argparse, hashlib, json, subprocess, shutil, tempfile
from pathlib import Path
import numpy as np
from PIL import Image
from devkitpro import tool

ROOT=Path(__file__).resolve().parents[1]
KEY='rd_dx_127_1'
SELECT={
 'course':{'uex_makuragi_alb','uex_rock01_alb','uex_mc_field_enkei_alb','uex_kakiwari_alb','uex_road01_alb','uex_road02_alb','uex_sgwood_alb','uex_sgwood2_alb','uex_grass_alb','uex_cliff03_alb','uex_cliff_all_alb'},
 'sky':{'vrairport_01_alb.1','vrairport_01_alb.2'},
}
PINS={'rd_dx_127_1_007': '885eb891a4d1a2a61fd4054a9d32f0e4a1993b53bad2a0820e7776edc57022a0', 'rd_dx_127_1_008': 'b502670350ad8b89fae768470040d8801d09c7d3e01176a27c0dd8fd8f1e135c', 'rd_dx_127_1_009': '1a3ca3c5647bb91b40c345f1c59bdca50e74b004a6db160184b639f41caeb264', 'rd_dx_127_1_011': '53db00475d719928ca1c568e3a83608fc050dcaa254ef0d96a53367be98a96fa', 'rd_dx_127_1_012': '80a766a9792cddd8b11761b79d60ebd11f5850fbca2af0a95b1d660c8cf77f58', 'rd_dx_127_1_014': 'c1ab0b865cc0fd92c7905c0b51c3863591eb7d24bd0985945072455ffc952b2e', 'rd_dx_127_1_016': '1529dd1c1ab3b40a96d7e13228c4d3b64d7246aab4e26aaa08aff54566db054b', 'rd_dx_127_1_017': '1b126d4b734815849eef8edb549dc9fd902f43c9cf67bcaac62c2b47fc21085f', 'rd_dx_127_1_018': '0300b86808c0f3a294586a22465c13722fc7f3602b57aaf7d6d1f6f0e3f5e686', 'rd_dx_127_1_019': 'ee331691e3003ccf9b7abf842cdbfba308a64b03f7a17adb936222d82972f320', 'rd_dx_127_1_020': '3901f49e00aae16d5e8977da4ed1057da32009ce608f94c493fe467ea6bc7615', 'rd_dx_127_1_sky_000': 'dcba6a7af19eb023e1edc3ff40a54c4c24e868c96a74328a21c154a8102538fe', 'rd_dx_127_1_sky_001': 'dcba6a7af19eb023e1edc3ff40a54c4c24e868c96a74328a21c154a8102538fe'}
MODEL_PINS={'course': 'b38892950637b4df951a43d8928faa3bfbb0f8640f697e70f901116267d2b2e9', 'sky': '1baa5ca2059a1f1ca8c2dde8370a8bb0e12540bb357741fdcc3ec7fa8d2ce4fb'}
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def stage_adjustment(stage, source_root):
 stage=Path(stage);source_root=Path(source_root)
 for part,expected in MODEL_PINS.items():
  if sha(ROOT/'build/rd-courses'/KEY/part/'model.json')!=expected:raise ValueError('Source model changed: '+part)
 for stem,expected in PINS.items():
  if sha(source_root/'textures'/f'{stem}.png')!=expected:raise ValueError('Source texture changed: '+stem)
 (stage/'textures').mkdir(parents=True,exist_ok=True);rows=[]
 for part,names in SELECT.items():
  d=json.loads((ROOT/'build/rd-courses'/KEY/part/'model.json').read_text());suffix='' if part=='course' else '_sky';found=set()
  for index,t in enumerate(d['textures']):
   name=t['name']
   if name not in names:continue
   found.add(name);stem=f'{KEY}{suffix}_{index:03d}';src=source_root/'textures'/f'{stem}.png';dst=stage/'textures'/f'{stem}.png'
   a=np.asarray(Image.open(src).convert('RGBA'));rgb=a[:,:,:3].astype(np.float64)/255.;v=np.max(rgb,axis=2,keepdims=True);factor=1+.35*(1-v)
   b=a.copy();b[:,:,:3]=np.floor(np.clip(rgb*factor,0,1)*255+.5).astype(np.uint8);Image.fromarray(b).save(dst)
   fmt='etc1a4' if np.min(a[:,:,3])<255 else 'etc1';encoded=dst.with_suffix('.t3x')
   subprocess.run([str(tool('tex3ds')),'-f',fmt,'-q','high','-z','none','-o',str(encoded),str(dst)],check=True,stdout=subprocess.DEVNULL)
   old=np.max(a[:,:,:3],axis=2);new=np.max(b[:,:,:3],axis=2)
   rows.append(dict(source=name,part=part,stem=stem,source_sha256=sha(src),png_sha256=sha(dst),t3x_sha256=sha(encoded),format=fmt,alpha_unchanged=bool(np.array_equal(a[:,:,3],b[:,:,3])),before_mean=float(old.mean()),after_mean=float(new.mean()),before_white=int((old==255).sum()),after_white=int((new==255).sum()),pixels=int(old.size)))
  if found!=names:raise ValueError('Missing selected textures '+str(names-found))
 report={'course':KEY,'curve':'max-RGB proportional gain 1+0.35*(1-maxRGB), rounded to byte','original_parity':False,'items':rows};(stage/'brightness-receipt.json').write_text(json.dumps(report,indent=2)+'\n');return report
def apply_adjustment(output):
 # Generate and validate every file before replacing any runtime texture.
 output=Path(output)
 with tempfile.TemporaryDirectory(prefix='rr1271-bright-') as tmp:
  tmp=Path(tmp);report=stage_adjustment(tmp,output)
  for row in report['items']:
   for ext in ('.png','.t3x'):
    dest=output/'textures'/(row['stem']+ext)
    pending=dest.with_suffix(dest.suffix+'.rr1271.tmp')
    shutil.copyfile(tmp/'textures'/(row['stem']+ext),pending);pending.replace(dest)
 return report

def main():
 p=argparse.ArgumentParser();p.add_argument('--stage',type=Path,required=True);args=p.parse_args()
 stage=args.stage.resolve();production=(ROOT/'sd-card').resolve()
 if stage==production or production in stage.parents:raise ValueError('Stage cannot be in runtime output')
 result=stage_adjustment(stage,ROOT/'sd-card/3ds/rd-3ds');print('staged',len(result['items']),'textures')
if __name__=='__main__':main()
