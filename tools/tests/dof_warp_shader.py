"""Check assembled ABI and straight-line point shader emissions.

Executes our assembly statements with constants decoded from the actual SHBIN.
This is a source/ABI model, not PICA instruction execution or GPU acceptance.
"""
from pathlib import Path
import json,math,re,struct
ROOT=Path(__file__).resolve().parents[2];W=ROOT/'build/rd-dof-warp'
raw=(W/'dof-warp.shbin').read_bytes();assert raw[:4]==b'DVLB'and struct.unpack_from('<I',raw,4)[0]==2
dvle=struct.unpack_from('<2I',raw,8)
def f24(bits):
    if bits&0x7fffff==0:return 0.
    return struct.unpack('<f',struct.pack('<I',(bits&0x800000)<<8|(((bits>>16)&127)+64)<<23|(bits&65535)<<7))[0]
def shader(path,index):
    off=dvle[index];assert raw[off+6]==index
    a,n=struct.unpack_from('<2I',raw,off+0x18);consts=[struct.unpack_from('<HH4I',raw,off+a+20*i)for i in range(n)]
    assert len(consts)==1 and consts[0][:2]==(2,95)
    a,n=struct.unpack_from('<2I',raw,off+0x28);outs=[struct.unpack_from('<HHI',raw,off+a+8*i)for i in range(n)]
    assert outs==([(0,0,15),(2,1,15)]if index==0 else[(0,0,15),(2,1,15),(3,2,15),(5,3,15)])
    if index:assert raw[off+0x14]==0 # GSH_POINT, SDK example's point mode
    procs={};outputs=[];entry=None;current=None;constant=None
    for line in path.read_text().splitlines():
        s=line.split(';')[0].strip()
        if not s:continue
        if s.startswith('.constf '):constant=s.split()[1].split('(')[0]
        elif s.startswith('.out '):outputs.append(s.split()[1])
        elif s.startswith('.entry '):entry=s.split()[1]
        elif s.startswith('.proc '):current=s.split()[1];procs[current]=[]
        elif s=='.end':current=None
        elif current:procs[current].append(s)
        elif not s.startswith('.gsh '):assert s.startswith('.'),s
    assert entry in procs and constant
    constants=list(map(f24,consts[0][2:]));return procs,outputs,entry,constant,constants
vsh=shader(ROOT/'src/dof_warp.v.pica',0);gsh=shader(ROOT/'src/dof_warp.g.pica',1)
def execute(spec,inputs):
    procs,outputs,entry,name,constants=spec
    regs={name:constants,**inputs};written={};emissions=[];triangles=[];slots={};state=[0,False]
    def read(s):
        sign=-1 if s.startswith('-')else 1;s=s.lstrip('-');key,_,swizzle=s.partition('.')
        value=regs[key];swizzle=swizzle or'xyzw';swizzle+=swizzle[-1]*(4-len(swizzle))
        return [sign*value['xyzw'.index(c)]for c in swizzle]
    def write(dest,value):
        key,_,mask=dest.partition('.');mask=mask or'xyzw';regs.setdefault(key,[math.nan]*4)
        for c in mask:
            if key in outputs:
                assert (key,c)not in written,(key,c);written[key,c]=True
            regs[key]['xyzw'.index(c)]=value['xyzw'.index(c)]
    def complete():assert len(written)==len(outputs)*4 and all(math.isfinite(v)for key in outputs for v in regs[key])
    def run(proc):
        for s in procs[proc]:
            op,_,tail=s.partition(' ');args=[a.strip()for a in tail.split(',')]
            if op=='mov':write(args[0],read(args[1]))
            elif op in('add','mul'):
                a,b=read(args[1]),read(args[2]);write(args[0],[x+y if op=='add'else x*y for x,y in zip(a,b)])
            elif op=='call':run(args[0])
            elif op=='setemit':state[:]=[int(args[0]),len(args)>1 and args[1]=='prim']
            elif op=='emit':
                complete();out={key:regs[key][:]for key in outputs};slots[state[0]]=out;emissions.append(out)
                if state[1]:triangles.append([slots[i]for i in range(3)])
                written.clear()
            elif op=='end':return
            else:raise AssertionError(s)
    run(entry)
    if not emissions:complete()
    return regs,emissions,triangles
count=0;max_error=0.
for y in range(240):
    for x in range(400):
        uv=[.123456,.654321,0.,1.]
        regs,_,_=execute(vsh,{'v0':[float(x),float(y),0.,1.],'v1':uv})
        _,emits,triangles=execute(gsh,{'v0':regs['point'],'v1':regs['uv']})
        assert len(emits)==4 and len(triangles)==2
        for e,(px,py)in zip(emits,[(x,y),(x+1,y),(x,y+1),(x+1,y+1)]):
            p=e['position'];assert p[2:]==[-.5,1.]
            error=max(abs((1-p[1])*200-px),abs((1-p[0])*120-py));max_error=max(max_error,error);assert error<.02
            assert e['tc0']==e['tc1']==[uv[0],uv[1],0.,0.]and e['colour']==[1.]*4
        assert triangles[0][0]is emits[0]and triangles[1][0]is emits[3]
        count+=1
result=dict(model='Source statement interpreter with actual SHBIN float24 constants; not hardware ISA/GPU execution',pixels=count,triangles=count*2,allOutputComponentsWrittenOncePerEmit=True,binaryEntries=2,gshMode='point',stride=2,maxDecodedConstantPixelCornerError=max_error,targetRasterPrecision='pending')
(W/'shader-verification.json').write_text(json.dumps(result,indent=2)+'\n')
print('PASS shader ABI and',count,'pixel quads,',count*2,'triangle emissions; full output writes/constantUV, nominal corner error',max_error,'pixels; GPU pending')
