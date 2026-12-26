from pathlib import Path
import json,struct,hashlib,subprocess,concurrent.futures,re,math,time,os
R=Path(__file__).resolve().parents[1];W=Path(os.environ.get('RD_MUSIC_WORK',str(R/'build/rd-music-analysis')));W.mkdir(parents=True,exist_ok=True);O=R/'sd-card/3ds/rd-3ds';D=(O/'audio/sound.arc').read_bytes();h=struct.unpack_from('<4sI10I8H',D);ns,nf,nb,ng,ni,np,strings=h[2:9];fo=64+44*ns;so=fo+24*nf+4*nb+8*ng+4*ni+np
SLOTS=[0x7d,0x77,0x79,0x8b,0x7b,0x7f,0x81,0x83,0x75,0x87,0x8d,0x8f,0x91,0x93,0x89,0x85,0xa5,0xa7,0xa9,0xab,0xad,0xb1,0xb3,0xaf,0x99,0x97,0x9f,0x9d,0xa3,0xa1,0x9b,0x95,0xb5,0xb7,0xbb,0xb9,0xbd,0xbf,0xc1,0xc3,0xc5,0xc7]
def sound(sid):
 at=64+sid*44;file=struct.unpack_from('<I',D,at+16)[0];idx=struct.unpack_from('<I',D,fo+file*24+20)[0];p=D[so+idx:].split(b'\0')[0].decode();return dict(path='audio/'+p,volume=D[at+1]/127,sound=sid)
def meta(path):
 d=(O/path).read_bytes();H=struct.unpack_from('>I',d,16)[0];base=H+8
 def u(p):return struct.unpack_from('>I',d,p)[0]
 info=base+u(H+12);tracks=base+u(H+20);count,typ=d[tracks:tracks+2];rows=[]
 for i in range(count):
  at=base+u(tracks+8+i*8);vol,pan,n,start=(127,64,d[at],at+1)if typ==0 else(d[at],d[at+1],d[at+8],at+9);rows.append(dict(volume=vol/127,pan=pan,channels=list(d[start:start+min(2,n)])))
 if not rows:rows=[dict(volume=1,pan=64,channels=list(range(min(2,d[info+2]))))]
 return dict(channels=d[info+2],rate=int.from_bytes(d[info+3:info+6],'big'),samples=u(info+12),loopStart=u(info+8),tracks=rows,sha256=hashlib.sha256(d).hexdigest())
def active(sid,count):
 if sid in [0x7b,0x7c,0x83,0x84,0x89,0x8a,0x8d,0x8e,0x91,0x92]:return [0]
 if sid in [0x85,0x86]:return [i for i in [0,3]if i<count]
 return list(range(count))
cat=json.loads((R/'project/deluxe-official-catalog.json').read_text());entries=[e for c in cat['categories']for e in c['entries']];jobs={};requests=[]
for e in entries:
 stock='stock_course'in e
 if stock:
  sid=SLOTS[e['music_slot']];a=sound(sid);paths=[(0,a['path'],sid,1)]
 else:
  paths=[]
  for f in range(2):
   sid=SLOTS[e['music_slot']]+f;normal=e.get('music_normal','');path=(e.get('music_final')or normal)if f else normal;rate=1.06 if f and normal and not e.get('music_final')else 1;paths.append((f,path or sound(sid)['path'],sid,rate))
 for final,path,sid,rate in paths:
  m=meta(path);acts=active(sid,len(m['tracks']));key=json.dumps([path,acts,rate]);job=dict(path=path,active=acts,rate=rate,metadata=m);jobs[key]=job;requests.append(dict(key=e['key'],content='rd_'+e['key'].replace(':','_'),stock=stock,final=final,job=key,bankVolume=sound(sid)['volume']))
cache=W/'music-measurements.json';old=json.loads(cache.read_text())if cache.exists()else{}
def analyze(pair):
 key,j=pair;m=j['metadata']
 if key in old and old[key]['sha256']==m['sha256']:return key,old[key]
 chans=[[],[]]
 for i in j['active']:
  t=m['tracks'][i];c=t['channels'];g=t['volume'];
  for side in range(2):chans[side].append(f'{g:.9f}*c{c[min(side,len(c)-1)]}')
 pan='pan=stereo|c0='+('+'.join(chans[0])or'0*c0')+'|c1='+('+'.join(chans[1])or'0*c0')
 filt=pan+(f",asetrate={round(m['rate']*j['rate'])}"if j['rate']!=1 else'')+',ebur128=peak=true'
 p=subprocess.run(['ffmpeg','-nostdin','-hide_banner','-nostats','-i',str(O/j['path']),'-af',filt,'-f','null','-'],capture_output=True,text=True);assert p.returncode==0,(j['path'],p.stderr[-900:])
 summary=p.stderr[p.stderr.rfind('Summary:'):];I=re.search(r'I:\s*(-?[\d.]+) LUFS',summary);peak=re.search(r'Peak:\s*(-?[\d.]+) dBFS',summary);assert I and peak,(j['path'],summary)
 return key,dict(lufs=float(I[1]),truePeakDb=float(peak[1]),sha256=m['sha256'],seconds=m['samples']/m['rate'],filter=filt)
start=time.monotonic();result={}
with concurrent.futures.ThreadPoolExecutor(max_workers=4)as pool:
 for i,(key,value)in enumerate(pool.map(analyze,jobs.items()),1):
  result[key]=value
  if i%40==0:print('MEASURED',i,'/',len(jobs),'seconds',round(time.monotonic()-start),flush=True)
cache.write_text(json.dumps(result,indent=2)+'\n');refs=[result[r['job']]['lufs']+20*math.log10(r['bankVolume'])for r in requests if r['stock']];assert len(refs)==32;target=sum(refs)/32
rows=[]
for r in requests:
 if r['stock']:continue
 value=result[r['job']];effective=value['lufs']+20*math.log10(r['bankVolume']);gain=10**((target-effective)/20);rows.append(dict(**r,measuredLufs=effective,targetLufs=target,gain=gain,peakAfterDb=value['truePeakDb']+20*math.log10(r['bankVolume']*gain)))
report=dict(referenceCourses=32,targetLufs=target,referenceLufs=refs,uniqueDecodeJobs=len(jobs),nonstockVersions=len(rows)//2,rows=rows,stockUnmodified=True,rawAudioFilesUnmodified=True,seconds=round(time.monotonic()-start));(W/'music-report.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS music analysis target',target,'gain range',min(r['gain']for r in rows),max(r['gain']for r in rows),'maxPeak',max(r['peakAfterDb']for r in rows),flush=True)
