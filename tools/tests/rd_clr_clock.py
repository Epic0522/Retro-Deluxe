"""Exercise the actual exporter, DOBJ writer and native CLR clock consumer.

Only a temporary in-memory C1-to-C0 animation reassignment is synthetic.
Original BRRES and active course resources are preserved.
"""
import json
import os
from pathlib import Path
import struct
import subprocess
ROOT = Path(__file__).resolve().parents[2]
work = ROOT / 'build/dx-feedback-11/clr-clock'
work.mkdir(parents=True, exist_ok=True)
subprocess.run(['node', 'tools/bundle_cooker.mjs', 'tools/export_brres.ts'], cwd=ROOT, check=True)
source = (ROOT / 'build/export_brres.mjs').read_text()
marker = 'var archive = parse(new ArrayBufferSlice(data.buffer, data.byteOffset, data.byteLength));'
assert source.count(marker) == 1
mutation = '''
const clr=archive.clr0[0].matAnimations.find(m=>m.materialName==='mat_teresa_body');
clr.clrAnimations[4]=clr.clrAnimations[5];clr.clrAnimations[5]=undefined;
'''
exporter = work / 'synthetic-export.mjs'
exporter.write_text(source.replace(marker, marker + mutation))
folder = work / 'export'
bank = folder / 'bank.dobj'
env = {**os.environ, 'MKW_OBJECT_MATERIALS': '1', 'MKW_RETAIL_LIGHTING': '1',
       'MKW_FREEZE_NONLINEAR_UV': '1', 'MKW_OBJECT_BANK': str(bank)}
with (work / 'export.log').open('w') as log:
    subprocess.run(['node', str(exporter), str(ROOT / 'assets/courses/rd_dx_53_1/pukupuku.brres'),
                    str(folder), 'pukupuku'], env=env, cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
data = json.loads((folder / 'model.json').read_text())
shape = data['models'][0]['shapes'][0]
track = shape['tevProgram']['objectColorTrack']
assert 'colorTrack' not in shape['tevProgram']
assert track['loop'] and len(track['samples']) == 60
expected = work / 'expected.bin'
expected.write_bytes(struct.pack('<2I', track['stage'], len(track['samples'])) + struct.pack('<60I', *track['samples']))
flags = ['-std=c++23', '-O1', '-DREVOLUTION', '-include', 'algorithm', '-include', 'bit',
         '-ffunction-sections', '-fdata-sections', '-Itools/preview-host', '-Iinclude',
         '-Ivendor/kinoko/include', '-Ivendor/kinoko/source']
executable = work / 'native-clr-clock'
subprocess.run(['clang++', *flags, 'tools/tests/rd_clr_clock.cpp', 'src/object_bank.cpp',
                '-Wl,-dead_strip', '-o', str(executable)], cwd=ROOT, check=True)
subprocess.run([str(executable), str(bank), str(expected)], cwd=ROOT, check=True)

raw = bank.read_bytes()
name = b'pukupuku\0'
assert raw.count(name) == 1
start = raw.index(name)
clr_count = struct.unpack_from('<I', raw, start + 40)[0]
assert clr_count == 1
flags_at = start + 44 + 4 * clr_count
for flag, mode in [(1, 'legacy'), (16 | (5 << 5), 'reject'), (17, 'reject'), (256, 'reject')]:
    changed = bytearray(raw)
    struct.pack_into('<I', changed, flags_at, flag)
    fixture = work / (mode + '-' + str(flag) + '.dobj')
    fixture.write_bytes(changed)
    subprocess.run([str(executable), str(fixture), str(expected), mode], cwd=ROOT, check=True)
print('PASS legacy CLR bank and malformed TEV stage/flag rejection')
