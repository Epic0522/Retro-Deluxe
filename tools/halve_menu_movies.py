#!/usr/bin/env python3
"""Immutable original GMV1 -> half dimensions and half FPS, native ETC1.

Keep every second source frame, resize the complete shared atlas with BOX,
and use the existing production ETC1 encoder/tile layout. Audio and region
coordinates are unchanged. An odd source count rounds up by one half-rate
frame, extending its last hold by at most one original frame period.
"""
from pathlib import Path
import argparse, concurrent.futures, hashlib, json, math, re, struct, time
import numpy as np
import texture2ddecoder
from PIL import Image
from preview_etc1 import encode

ROOT = Path(__file__).resolve().parents[1]
HEADER = struct.Struct('<4sIHH5I32x')

def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''): h.update(b)
    return h.hexdigest()

def decode(raw, width, height):
    standard = np.frombuffer(raw, np.uint8).reshape(height//8, width//8, 2, 2, 8).transpose(0, 2, 1, 3, 4).reshape(-1, 8)[:, ::-1].copy().tobytes()
    return Image.frombytes('RGBA', (width, height), texture2ddecoder.decode_etc1(standard, width, height), 'raw', 'BGRA')

def convert(job):
    source, target = map(Path, job)
    target.parent.mkdir(parents=True, exist_ok=True)
    record = target.with_suffix('.json')
    if target.exists() and record.exists():
        old = json.loads(record.read_text())
        if old['inputSha256'] == digest(source) and old['outputSha256'] == digest(target): return old
    start = time.monotonic(); h = hashlib.sha256()
    temporary = target.with_suffix('.partial')
    errors = []
    with source.open('rb') as f, temporary.open('wb') as out:
        raw_header = f.read(64); h.update(raw_header)
        magic, version, width, height, count, num, den, size, offset = HEADER.unpack(raw_header)
        assert magic == b'GMV1' and version == 1 and offset == 64 and size == width*height//2
        assert width >= 16 and height >= 16 and width % 16 == height % 16 == 0
        w, hh, frames = width//2, height//2, (count+1)//2
        divisor = math.gcd(num, den*2); n, d = num//divisor, den*2//divisor
        out.write(HEADER.pack(b'GMV1', 1, w, hh, frames, n, d, w*hh//2, 64))
        for i in range(count):
            raw = f.read(size); assert len(raw) == size; h.update(raw)
            if i % 2: continue
            image = decode(raw, width, height).resize((w, hh), Image.Resampling.BOX)
            data = encode(image); assert len(data) == w*hh//2
            # Decode every generated frame to exercise channels, block order
            # and complete frame payload; quantify the lossy ETC1 re-encode.
            restored = decode(data, w, hh)
            delta = np.asarray(image, dtype=np.int16)[:, :, :3] - np.asarray(restored, dtype=np.int16)[:, :, :3]
            errors.append(float(np.abs(delta).mean()))
            out.write(data)
        assert not f.read(1)
    assert temporary.stat().st_size == 64 + frames*w*hh//2
    temporary.replace(target)
    result = dict(path='3ds/rd-3ds/movies/'+source.name, format='GMV1 native ETC1',
                  inputBytes=source.stat().st_size, inputSha256=h.hexdigest(),
                  outputBytes=target.stat().st_size, outputSha256=digest(target),
                  originalWidth=width, originalHeight=height, originalFrames=count,
                  originalNumerator=num, originalDenominator=den,
                  width=w, height=hh, frames=frames, numerator=n, denominator=d,
                  durationExtensionSeconds=(frames*2-count)*den/num,
                  allFramesDecoded=True, rgbMeanAbsoluteError=float(np.mean(errors)),
                  worstFrameMeanAbsoluteError=max(errors), seconds=round(time.monotonic()-start, 2))
    record.write_text(json.dumps(result, indent=2)+'\n')
    print('CONVERTED', source.name, result['outputBytes'], 'bytes', result['seconds'], 's', flush=True)
    return result

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--input', type=Path, default=ROOT/'sd-card/3ds/rd-3ds/movies')
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--manifest', type=Path, default=ROOT/'releases/RD-3DS-DeluxeX-Official-Test/package-verification.json')
    p.add_argument('--only', action='append'); p.add_argument('--workers', type=int, default=2)
    p.add_argument('--update-metadata', action='store_true', help='Update generated stream sizes/counts/FPS, leaving all normalized regions unchanged')
    a = p.parse_args()
    names = sorted({Path(r['path']).name for r in json.loads(a.manifest.read_text())['files'] if r['path'].startswith('3ds/rd-3ds/movies/') and r['path'].endswith('.gmv')})
    jobs = [(str(a.input/name), str(a.output/name)) for name in names if not a.only or name in a.only]
    with concurrent.futures.ProcessPoolExecutor(max_workers=a.workers) as pool: rows = list(pool.map(convert, jobs))
    receipt = dict(format='GMV1 ETC1 half width/height/FPS', movies=len(rows),
                   originalBytes=sum(r['inputBytes'] for r in rows), outputBytes=sum(r['outputBytes'] for r in rows),
                   allFramesDecoded=True, originalsUnchanged=True, audioUnchanged=True,
                   normalizedAtlasRegionsUnchanged=True, targetAcceptance='pending', rows=rows)
    (a.output/'encoding-receipt.json').write_text(json.dumps(receipt, indent=2)+'\n')
    if a.update_metadata:
        assert len(rows) == 102 and not a.only
        by_path = {r['path'].removeprefix('3ds/rd-3ds/'): r for r in rows}
        updated = set()
        pattern = r'\{"(movies/[^"\n]+\.gmv)",\d+,\d+,\d+,[\d.]+f\}'
        for name in ['menu_movie_assets.hpp', 'rd_movie_streams.inc', 'rd_battle_movie_streams.inc']:
            path = ROOT/'include/mkw'/name
            def replace(m):
                row = by_path[m[1]]; updated.add(m[1])
                return '{"%s",%d,%d,%d,%.8ff}' % (m[1], row['width'], row['height'], row['frames'], row['numerator']/row['denominator'])
            path.write_text(re.sub(pattern, replace, path.read_text()))
        # Nine retained files (staff credits and retired standalone previews)
        # are outside UiMovieStreams and read their own headers if requested.
        assert len(updated) == 93 and updated <= set(by_path)
        receipt['uiMetadataPaths'] = len(updated)
        receipt['headerOnlyPaths'] = sorted(set(by_path)-updated)
        (a.output/'encoding-receipt.json').write_text(json.dumps(receipt, indent=2)+'\n')
    print('PASS', len(rows), 'movies', receipt['originalBytes'], '->', receipt['outputBytes'], flush=True)

if __name__ == '__main__': main()
