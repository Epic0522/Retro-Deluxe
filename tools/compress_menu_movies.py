#!/usr/bin/env python3
"""Repack existing GMV1 ETC1 bytes into random-access lossless GMV2.

No rendering, resize, frame dropping, image encoding or temporal dependencies.
Source movies remain unchanged; output conversion is staged separately.
"""
from pathlib import Path
import argparse,concurrent.futures,ctypes,hashlib,json,shutil,struct,subprocess,time,zlib
ROOT=Path(__file__).resolve().parents[1]
HEADER=struct.Struct('<4sIHH5I32x')
def digest(path):
 h=hashlib.sha256()
 with path.open('rb')as f:
  for b in iter(lambda:f.read(1<<20),b''):h.update(b)
 return h.hexdigest()
def convert(row,args):
 relative=row['path'][len('3ds/rd-3ds/'):];source=args.input_root/relative;target=args.output_root/relative;receipt=target.with_suffix('.json')
 row=dict(row,sha256=row.get('sha256')or digest(source))
 if receipt.exists()and target.exists():
  old=json.loads(receipt.read_text())
  if old.get('inputSha256')==row['sha256']and old.get('outputBytes')==target.stat().st_size and digest(target)==old.get('outputSha256'):
   print('RESUME',relative,old['outputBytes'],flush=True);return old
 lib=ctypes.CDLL(str(args.library));lib.LZ4_compress_HC.argtypes=[ctypes.c_char_p,ctypes.c_void_p,ctypes.c_int,ctypes.c_int,ctypes.c_int];lib.LZ4_compress_HC.restype=ctypes.c_int
 target.parent.mkdir(parents=True,exist_ok=True);temporary=target.with_suffix('.partial');seen={};hasher=hashlib.sha256();start=time.monotonic();unique=0;references=0
 with source.open('rb')as inp,temporary.open('w+b')as out:
  header=inp.read(64);hasher.update(header);magic,version,width,height,count,num,den,frameBytes,offset=HEADER.unpack(header)
  assert magic==b'GMV1'and version==1 and offset==64 and frameBytes==width*height//2 and 0<count<=50000
  assert source.stat().st_size==64+frameBytes*count
  blocks=(height//8+7)//8;index=bytearray(count*blocks*12);out.write(bytes(64+len(index)))
  blockBytes=width*32;buffer=ctypes.create_string_buffer(blockBytes+blockBytes//255+16)
  for frame in range(count):
   data=inp.read(frameBytes);assert len(data)==frameBytes;hasher.update(data)
   for block in range(blocks):
    raw=data[block*blockBytes:(block+1)*blockBytes];key=(len(raw),hashlib.sha256(raw).digest());entry=seen.get(key)
    if entry is None:
     n=lib.LZ4_compress_HC(raw,buffer,len(raw),len(buffer),9);assert n>0
     payload=buffer.raw[:n]if n<len(raw)else raw;coded=len(payload)|(0x80000000 if n>=len(raw)else 0)
     entry=(out.tell(),coded,zlib.crc32(raw));assert entry[0]+len(payload)<0x80000000
     out.write(payload);seen[key]=entry;unique+=1
    else:references+=1
    struct.pack_into('<III',index,(frame*blocks+block)*12,*entry)
  assert not inp.read(1)and hasher.hexdigest()==row['sha256'],'Source changed or does not match delivered movie'
  length=out.tell();header2=bytearray(HEADER.pack(b'GMV2',2,width,height,count,num,den,frameBytes,64));struct.pack_into('<III',header2,32,8,12,length);struct.pack_into('<I',header2,60,zlib.crc32(header2[:60]));out.seek(0);out.write(header2);out.write(index);out.flush()
 if temporary.stat().st_size>=row['bytes']:
  shutil.copyfile(source,temporary);formatName='GMV1-no-size-benefit'
 else:formatName='GMV2-LZ4HC9-independent-blocks-dedup'
 # Actual production codec validates every frame against the existing GPU bytes.
 checked=subprocess.run([str(args.verifier),str(source),str(temporary)],capture_output=True,text=True)
 if checked.returncode:raise RuntimeError(relative+' validation failed\n'+checked.stdout+checked.stderr)
 temporary.replace(target)
 result=dict(path=row['path'],format=formatName,inputSha256=row['sha256'],inputBytes=row['bytes'],outputSha256=digest(target),outputBytes=target.stat().st_size,ratio=target.stat().st_size/row['bytes'],frames=count,width=width,height=height,fpsNumerator=num,fpsDenominator=den,uniqueBlocks=unique,repeatedBlockReferences=references,productionCodecVerification=checked.stdout.strip(),seconds=round(time.monotonic()-start,3),sourceUntouched=True)
 receipt.write_text(json.dumps(result,indent=2)+'\n');print('CONVERTED',relative,row['bytes'],'->',result['outputBytes'],round(result['ratio']*100,2),'%',flush=True);return result

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--input-root',type=Path,default=ROOT/'sd-card/3ds/rd-3ds');p.add_argument('--output-root',type=Path,default=ROOT/'build/rd-movie-compression/converted');p.add_argument('--manifest',type=Path,default=ROOT/'releases/RD-3DS-DeluxeX-Official-Test/package-verification.json');p.add_argument('--library',type=Path,default=ROOT/'build/rd-movie-compression/liblz4-host.dylib');p.add_argument('--verifier',type=Path,default=ROOT/'build/rd-movie-compression/verify-movie');p.add_argument('--workers',type=int,default=2);p.add_argument('--only',action='append');a=p.parse_args();a.library=a.library.resolve();a.verifier=a.verifier.resolve()
 manifest=json.loads(a.manifest.read_text());rows=[r for r in manifest['files']if r['path'].startswith('3ds/rd-3ds/movies/')and r['path'].endswith('.gmv')and(not a.only or Path(r['path']).name in a.only)];assert rows
 with concurrent.futures.ThreadPoolExecutor(max_workers=a.workers)as pool:results=list(pool.map(lambda r:convert(r,a),rows))
 total=sum(r['inputBytes']for r in results);packed=sum(r['outputBytes']for r in results);receipt=dict(format='GMV2 lossless LZ4 blocks with dedup; legacy fallback if no gain',movies=len(results),originalBytes=total,compressedBytes=packed,savedBytes=total-packed,ratio=packed/total,sourceRoot=str(a.input_root),outputRoot=str(a.output_root),sourceMoviesRetained=True,allFramesVerifiedByProductionCodec=True,originalFramesPixelsResolutionTimingUnchanged=True,rows=results)
 a.output_root.mkdir(parents=True,exist_ok=True);(a.output_root/'compression-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');print('PASS total',total,'->',packed,'saved',total-packed,flush=True)
if __name__=='__main__':main()
