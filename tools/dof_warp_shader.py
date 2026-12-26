#!/usr/bin/env python3
"""Build the separate DOF point shader; leave the scene/effect shader unchanged."""
from pathlib import Path
import hashlib,json,subprocess
ROOT=Path(__file__).resolve().parents[1]
def generate():
    work=ROOT/'build/rd-dof-warp';work.mkdir(parents=True,exist_ok=True)
    inputs=[ROOT/'src/dof_warp.v.pica',ROOT/'src/dof_warp.g.pica']
    binary=work/'dof-warp.shbin'
    subprocess.run(['/opt/devkitpro/tools/bin/picasso','-o',str(binary),*[str(p)for p in inputs]],check=True)
    raw=binary.read_bytes()
    lines=['#pragma once','#include <cstdint>','namespace mkw {','alignas(4) inline constexpr std::uint8_t DofWarpShader[]={']
    lines+= [','.join(str(v)for v in raw[off:off+32])+','for off in range(0,len(raw),32)]
    lines+=['};','}']
    (ROOT/'include/mkw/dof_warp_shader_data.hpp').write_text('\n'.join(lines)+'\n')
    (work/'shader-source.json').write_text(json.dumps(dict(bytes=len(raw),sha256=hashlib.sha256(raw).hexdigest(),sources={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest()for p in inputs},runtimeGpuEvidence=False),indent=2)+'\n')
    print('PASS separate DOF point shader assembled',len(raw),'bytes')
if __name__=='__main__':generate()
