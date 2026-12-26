#!/usr/bin/env python3
"""Copy only immutable game assets; preserve SD saves/config/shared firmware.

Default is a dry run. Dad can explicitly run --apply against his SD root.
The assistant never invokes this tool on a physical SD card.
"""
from pathlib import Path
import argparse,hashlib,json,shutil
PREFIX='3ds/rd-3ds/'
def sha(p):
 h=hashlib.sha256()
 with p.open('rb')as f:
  for b in iter(lambda:f.read(1<<20),b''):h.update(b)
 return h.hexdigest()
def safe(root,relative):
 p=Path(relative)
 if p.is_absolute()or '..'in p.parts or not relative.startswith(PREFIX):raise ValueError('Not a game asset path: '+relative)
 # CFL_Res.dat is the immutable Mii library, not a save.
 if (p.suffix.lower()in ['.dat','.bak','.3dsmii']and relative!=PREFIX+'mii/CFL_Res.dat')or p.name=='last-license.txt':raise ValueError('Writable profile is not an install asset')
 if len(p.parts)==3 and p.name not in {'rd-3ds.3dsx','menu.pak','race.pak','resources.pak','courses-0.pak','courses-1.pak'}:raise ValueError('Unknown root file; preserve config')
 out=root/p
 if not out.resolve().is_relative_to(root.resolve()):raise ValueError('Path leaves target root')
 return out

def install(package,sdroot,apply=False):
 manifest=json.loads((package/'package-verification.json').read_text());cleanup=json.loads((package/'已合包旧资源清单.json').read_text());source=package/'SD卡根目录';assets=[r for r in manifest['files']if r['path'].startswith(PREFIX)]
 for r in assets:safe(source,r['path']);safe(sdroot,r['path'])
 for r in cleanup['rows']:safe(sdroot,PREFIX+r['path'])
 result=dict(files=len(assets),bytes=sum(r['bytes']for r in assets),oldPackedFiles=len(cleanup['rows']),removed=0,modifiedOldFilesKept=[],applied=apply,saveConfigFirmwareTouched=False)
 if not apply:return result
 lookup={r['path']:r for r in assets}
 for r in cleanup['required']:assert lookup[r['path']]['sha256']==r['sha256']
 assets.sort(key=lambda r:(0 if r['path'].endswith('/rd-3ds.3dsx')else 1 if r in cleanup['required']else 2,r['path']))
 for i,r in enumerate(assets,1):
  inp=safe(source,r['path']);out=safe(sdroot,r['path']);assert inp.is_file()and inp.stat().st_size==r['bytes']
  out.parent.mkdir(parents=True,exist_ok=True);tmp=out.with_suffix(out.suffix+'.install-next');shutil.copyfile(inp,tmp)
  if r.get('sha256'):assert sha(tmp)==r['sha256'],r['path']
  tmp.replace(out)
  if i%50==0:print('COPIED',i,'/',len(assets),flush=True)
 # Require the exact newly installed program/containers before removing any
 # old immutable files. Unknown or modified old resources remain untouched.
 for r in cleanup['required']:assert sha(safe(sdroot,r['path']))==r['sha256'],r['path']
 for r in cleanup['rows']:
  p=safe(sdroot,PREFIX+r['path'])
  if not p.is_file():continue
  if sha(p)!=r['sha256']:result['modifiedOldFilesKept'].append(r['path']);continue
  p.unlink();result['removed']+=1
 return result

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('sd_root',type=Path);p.add_argument('--apply',action='store_true');p.add_argument('--package',type=Path,default=Path(__file__).resolve().parent);a=p.parse_args();print(json.dumps(install(a.package,a.sd_root,a.apply),ensure_ascii=False,indent=2))
if __name__=='__main__':main()
