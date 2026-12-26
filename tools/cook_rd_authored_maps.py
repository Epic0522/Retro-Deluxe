#!/usr/bin/env python3
"""Rasterize DX's authored map_model, never course scenery; stage grey/white RGBA maps.
The frozen map-only exporter + source SHA inventory lives in build/rd-art-overview.
"""
import argparse,hashlib,json,io,re,subprocess,concurrent.futures
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw,ImageFilter
from gx_tev_reference import evaluate_tev
from race_map_bake import raster,Texture as SampleTexture
from gclib.gx_enums import ImageFormat,PaletteFormat
from gclib.texture_utils import decode_image
from devkitpro import tool
ROOT=Path(__file__).resolve().parents[1];WORK=ROOT/'build/rd-art-overview'

def cook(row,output=None,convert=True):
 folder=WORK/'exports'/row['content'];d=json.loads((folder/'model.json').read_text());shapes=[s for m in d['models'] for s in m['shapes']]
 vertices=np.concatenate([s['vertices'] for s in shapes]).astype(float);nodes={n['name']:n['t'] for m in row['info']['nodes'] for n in m['nodes']}
 policy=ROOT/'project/rd-map-outline-fixes.json'
 rules=json.loads(policy.read_text()) if policy.exists() else {}
 corrected=rules.get('allBoundMaps',False) or row['key'] in rules.get('keys',[])
 correct_frame=row['key'] in rules.get('cameraKeys',[])
 lo=vertices[:,[0,2]].min(0);hi=vertices[:,[0,2]].max(0)
 if 'posLD' in nodes and 'posRU' in nodes:
  bounds=np.array([nodes['posLD'],nodes['posRU']])[:,[0,2]]
  if correct_frame:lo,hi=bounds.min(0),bounds.max(0)
  else:lo=np.minimum(lo,bounds.min(0));hi=np.maximum(hi,bounds.max(0))
 elif correct_frame:raise ValueError('Corrected map requires original posLD/posRU: '+row['key'])
 assert np.isfinite(vertices).all() and np.all(hi>lo),row['key']
 camera_lo,camera_hi=lo.copy(),hi.copy()
 pad=(hi-lo)*.035;lo-=pad;hi+=pad
 N=512;coverage=Image.new('L',(N,N));draw=ImageDraw.Draw(coverage)
 images={}
 for t in d['textures']:
  pal=folder/(t['file']+'.pal');raw=(folder/(t['file']+'.bin')).read_bytes();pb=pal.read_bytes() if pal.exists() else b''
  im=decode_image(io.BytesIO(raw),io.BytesIO(pb),ImageFormat(t['format']),PaletteFormat(t['paletteFormat'] or 0),len(pb)//2,t['width'],t['height']).convert('RGBA')
  obj=object.__new__(SampleTexture);obj.levels=[np.asarray(im,dtype=float)/255];images[t['name']]=obj
 for s in shapes:
  v=np.array(s['vertices'],dtype=float);mat=s['sourceMaterial'];samplers=mat['samplers'];vc=v[:,10:14]/255
  # Exported vertex streams already select the GX REG/vertex raster source.
  rgba=evaluate_tev(mat,{j:np.ones_like(vc) for j in range(8)},vc)
  points=(v[:,[0,2]]-lo)/(hi-lo)*(N-1)
  textured=bool(samplers) and any(np.asarray(images[a['name']].levels[0])[:,:,3].min()<.999 for a in samplers)
  for k in range(0,len(v),3):
   p=points[k:k+3]
   if not textured:
    if rgba[k:k+3,3].max()<.5:continue
    draw.polygon([tuple(a) for a in p],fill=255)
   else:
    cov=raster(p,N,N)
    if cov is None:continue
    yy,xx,*weights=cov;w=np.array(weights).T;rv=w@vc[k:k+3];maps={}
    for j,a in enumerate(samplers):
     uv=w@v[k:k+3,6:8];maps[j]=images[a['name']].sample(uv[:,0],uv[:,1],a['wrapS'],a['wrapT'],0)
    result=evaluate_tev(mat,maps,rv);ok=result[:,3]>=.5
    for x,y in zip(xx[ok],yy[ok]):draw.point((int(x),int(y)),fill=255)
 if correct_frame:
  yy,xx=np.mgrid[:N,:N];world_x=lo[0]+xx/(N-1)*(hi[0]-lo[0]);world_z=lo[1]+yy/(N-1)*(hi[1]-lo[1])
  inside=(world_x>=camera_lo[0])&(world_x<=camera_hi[0])&(world_z>=camera_lo[1])&(world_z<=camera_hi[1])
  coverage=Image.fromarray(np.where(inside,np.asarray(coverage),0).astype('uint8'))
 mask=coverage.resize((256,256),Image.Resampling.LANCZOS)
 assert mask.getbbox(),row['key']
 # Fixed presentation policy: preserve source route silhouette, grey surface,
 # white two-pixel outside stroke. No scenery, light or source colour survives.
 if corrected:
  # Circular in WORLD units, not square texture pixels. The ellipse in
  # raster space cancels the later X/Z stretch. Pinball keeps its exact
  # original frame and scale; only its outside white outline changes.
  pitch=(hi-lo)/(N-1);radius=4*max(pitch);rx,ry=np.ceil(radius/pitch).astype(int)
  source=np.pad(np.asarray(coverage),((ry,ry),(rx,rx)));expanded=np.zeros((N,N),dtype='uint8')
  for dy in range(-ry,ry+1):
   for dx in range(-rx,rx+1):
    if (dx*pitch[0])**2+(dy*pitch[1])**2<=radius*radius+1e-6:
     np.maximum(expanded,source[ry+dy:ry+dy+N,rx+dx:rx+dx+N],out=expanded)
  outer=Image.fromarray(expanded).resize((256,256),Image.Resampling.LANCZOS)
 else:outer=coverage.filter(ImageFilter.MaxFilter(9)).resize((256,256),Image.Resampling.LANCZOS)
 a=np.asarray(outer,dtype=float)/255;b=np.asarray(mask,dtype=float)/255
 rgb=np.where(a[:,:,None]>.0001,(255*(a-b)[:,:,None]+128*b[:,:,None])/np.maximum(a[:,:,None],1e-6),255)
 out=np.dstack([np.repeat(rgb,3,axis=2),a*255]).clip(0,255).astype('uint8');im=Image.fromarray(out)
 target=Path(output) if output else WORK
 name=f'textures/rd_art_map_{row["index"]:03d}.t3x';png=target/name.replace('.t3x','.png');png.parent.mkdir(exist_ok=True,parents=True);im.save(png)
 if convert:subprocess.run([str(tool('tex3ds')),'-f','rgba8','-z','none','-o',str(target/name),str(png)],check=True,stdout=subprocess.DEVNULL)
 return dict(**row,texture=name,frame=[float(lo[0]),float(lo[1]),float(hi[0]),float(hi[1])],pixels=int((np.asarray(mask)>127).sum()),png=str(png),size=[256,256],t3x_sha256=hashlib.sha256((target/name).read_bytes()).hexdigest() if convert else None,corrected=corrected,converted=convert,sourceCamera=[*camera_lo.tolist(),*camera_hi.tolist()])

def main():
 p=argparse.ArgumentParser();p.add_argument('--jobs',type=int,default=4);p.add_argument('--keys',nargs='*');p.add_argument('--active-bound',action='store_true');p.add_argument('--stage-only',action='store_true');p.add_argument('--output',type=Path);args=p.parse_args()
 if args.stage_only and not args.output:p.error('--stage-only requires a separate --output directory')
 target=args.output.resolve() if args.output else WORK
 if args.output:
  assert not any(target.is_relative_to((ROOT/n).resolve()) for n in ('sd-card','releases')),'Staging must not publish'
 target.mkdir(exist_ok=True,parents=True)
 rows=json.loads((WORK/'source-inventory.json').read_text());rows=[r for r in rows if not args.keys or r['key'] in args.keys]
 if args.active_bound:
  active=set(re.findall(r'"(textures/rd_art_map_\d+\.t3x)"',(ROOT/'include/mkw/rd_authored_maps.hpp').read_text()))
  rows=[r for r in rows if f'textures/rd_art_map_{r["index"]:03d}.t3x' in active]
  assert len(rows)==len(active),'Every active map must have its original forward source inventory'
 with concurrent.futures.ProcessPoolExecutor(max_workers=args.jobs) as pool:result=list(pool.map(cook,rows,[str(target)]*len(rows),[not args.stage_only]*len(rows)))
 (target/('maps-probe.json' if args.keys or args.active_bound else 'maps.json')).write_text(json.dumps(result,indent=2))
 print('Cooked authored grey/white maps',len(result),flush=True)
if __name__=='__main__':main()
