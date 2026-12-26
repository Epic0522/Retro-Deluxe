#!/usr/bin/env python3
"""Modern menu-video candidate: existing ETC1 -> H264 Baseline -> GMV3.

Preserves dimensions, frame count/rate and atlas regions. H264 is lossy;
original GMV1 files remain the input/reference and are never overwritten.
"""
from pathlib import Path
import argparse,concurrent.futures,hashlib,json,re,struct,subprocess,time,zlib
import numpy as np
import texture2ddecoder
ROOT=Path(__file__).resolve().parents[1];HEADER=struct.Struct('<4sIHH5I32x')
def digest(p):
 h=hashlib.sha256()
 with p.open('rb')as f:
  for b in iter(lambda:f.read(1<<20),b''):h.update(b)
 return h.hexdigest()
def access_units(data):
 starts=list(re.finditer(b'\x00\x00\x00?\x01',data));frames=[];unit=[]
 for i,m in enumerate(starts):
  n=data[m.end():starts[i+1].start()if i+1<len(starts)else len(data)];assert n
  kind=n[0]&31
  if kind==9:
   if unit:frames.append(unit);unit=[]
  elif kind in(1,5,7,8):unit.append(n)
 if unit:frames.append(unit)
 return frames

def encode(row,args):
 rel=row['path'][len('3ds/rd-3ds/'):];source=args.input_root/rel;target=args.output_root/rel;record=target.with_suffix('.json');target.parent.mkdir(parents=True,exist_ok=True)
 if target.exists()and record.exists():
  old=json.loads(record.read_text())
  if old.get('crf')==args.crf and old.get('inputBytes')==source.stat().st_size and digest(target)==old.get('outputSha256')and digest(source)==old.get('inputSha256'):
   print('RESUME',rel,old['outputBytes'],flush=True);return old
 start=time.monotonic();elementary=target.with_suffix('.h264.partial');hasher=hashlib.sha256()
 with source.open('rb')as f:
  rawHeader=f.read(64);hasher.update(rawHeader);magic,version,width,height,count,num,den,frameBytes,offset=HEADER.unpack(rawHeader);assert magic==b'GMV1'and version==1 and offset==64 and frameBytes==width*height//2 and width>=16 and height>=16
  cmd=['ffmpeg','-hide_banner','-loglevel','error','-f','rawvideo','-pixel_format','bgra','-video_size',f'{width}x{height}','-framerate',f'{num}/{den}','-i','pipe:0','-an','-c:v','libx264','-pix_fmt','yuv420p','-profile:v','baseline','-level:v','4.2','-preset','medium','-tune','zerolatency','-crf',str(args.crf),'-g','15','-keyint_min','15','-sc_threshold','0','-bf','0','-refs','1','-x264-params','cabac=0:repeat-headers=1:aud=1:sliced-threads=0','-threads','2','-f','h264','-y',str(elementary)]
  with target.with_suffix('.encode.log').open('w')as log:
   encoder=subprocess.Popen(cmd,stdin=subprocess.PIPE,stderr=log)
   try:
    for i in range(count):
     raw=f.read(frameBytes);assert len(raw)==frameBytes;hasher.update(raw)
     standard=np.frombuffer(raw,np.uint8).reshape(height//8,width//8,2,2,8).transpose(0,2,1,3,4).reshape(-1,8)[:,::-1].copy().tobytes()
     encoder.stdin.write(texture2ddecoder.decode_etc1(standard,width,height))
    encoder.stdin.close();assert encoder.wait()==0
   except BaseException:
    encoder.kill();encoder.wait();raise
  assert not f.read(1)
 if row.get('sha256'):assert hasher.hexdigest()==row['sha256']
 units=access_units(elementary.read_bytes());assert len(units)==count,(rel,len(units),count)
 index=bytearray(count*16);payload=[];at=64+len(index);key=0;maxUnit=0
 for frame,nals in enumerate(units):
  vcl=[n for n in nals if n[0]&31 in(1,5)];assert len(vcl)==1,'Encoder must emit a single VCL NAL per access unit'
  idr=vcl[0][0]&31==5
  if idr:key=frame;assert any(n[0]&31==7 for n in nals)and any(n[0]&31==8 for n in nals)
  assert frame-key<15
  data=b''.join(struct.pack('<I',len(n))+n for n in nals);struct.pack_into('<IIII',index,frame*16,at,len(data),key,zlib.crc32(data));at+=len(data);payload.append(data);maxUnit=max(maxUnit,len(data))
 assert at<0x80000000 and maxUnit<=2<<20
 header=bytearray(HEADER.pack(b'GMV3',3,width,height,count,num,den,width*height*2,64));struct.pack_into('<7I',header,32,1,16,at,maxUnit,15,66,1);struct.pack_into('<I',header,60,zlib.crc32(header[:60]))
 temp=target.with_suffix('.partial')
 with temp.open('wb')as out:
  out.write(header);out.write(index)
  for data in payload:out.write(data)
 checked=subprocess.run([str(args.verifier),str(temp),str(elementary)],capture_output=True,text=True)
 if checked.returncode:raise RuntimeError(rel+' container check failed\n'+checked.stdout+checked.stderr)
 probe=json.loads(subprocess.check_output(['ffprobe','-v','error','-select_streams','v:0','-count_frames','-show_entries','stream=codec_name,width,height,nb_read_frames,profile','-of','json',str(elementary)]))['streams'][0];assert int(probe['nb_read_frames'])==count and probe['width']==width and probe['height']==height and probe['codec_name']=='h264'
 temp.replace(target);elementary.unlink()
 result=dict(path=row['path'],format='GMV3 H264 Baseline, New3DS MVD candidate',crf=args.crf,inputBytes=source.stat().st_size,inputSha256=hasher.hexdigest(),outputBytes=target.stat().st_size,outputSha256=digest(target),frames=count,width=width,height=height,numerator=num,denominator=den,keyInterval=15,referenceFrames=1,bFrames=0,maxAccessUnit=maxUnit,productionParserCheck=checked.stdout.strip(),softwareDecodedFrames=count,seconds=round(time.monotonic()-start,2),command=cmd,targetMvdPictureMemoryTiming='pending')
 record.write_text(json.dumps(result,indent=2)+'\n');print('ENCODED',rel,result['inputBytes'],'->',result['outputBytes'],round(result['outputBytes']/1e6,2),'MB',flush=True);return result

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--input-root',type=Path,default=ROOT/'sd-card/3ds/rd-3ds');p.add_argument('--output-root',type=Path,default=ROOT/'build/rd-movie-compression/modern');p.add_argument('--manifest',type=Path,default=ROOT/'releases/RD-3DS-DeluxeX-Official-Test/package-verification.json');p.add_argument('--verifier',type=Path,default=ROOT/'build/rd-movie-compression/h264/verify-container');p.add_argument('--workers',type=int,default=2);p.add_argument('--crf',type=int,default=14);p.add_argument('--only',action='append');a=p.parse_args();a.verifier=a.verifier.resolve()
 manifest=json.loads(a.manifest.read_text());rows=[r for r in manifest['files']if r['path'].startswith('3ds/rd-3ds/movies/')and r['path'].endswith('.gmv')and(not a.only or Path(r['path']).name in a.only)]
 with concurrent.futures.ThreadPoolExecutor(max_workers=a.workers)as pool:results=list(pool.map(lambda row:encode(row,a),rows))
 result=dict(format='GMV3/H264 Baseline short GOP, New3DS MVD candidate',crf=a.crf,movies=len(results),originalBytes=sum(r['inputBytes']for r in results),compressedBytes=sum(r['outputBytes']for r in results),allFramesSoftwareDecoded=True,originalTimingAndAtlasDimensionsRetained=True,pixelExact=False,targetHardwareAcceptance='pending',rows=results)
 a.output_root.mkdir(parents=True,exist_ok=True);(a.output_root/'encoding-receipt.json').write_text(json.dumps(result,indent=2)+'\n');print('PASS modern video total',result['originalBytes'],'->',result['compressedBytes'],flush=True)
if __name__=='__main__':main()
