#!/usr/bin/env python3
"""Pack straight RGBA title-art frames in the existing platform animation order."""
import argparse
import re
import struct
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]


def frame_records():
    source = ROOT/'include/mkw/rd_course_loading_frames.inc'
    rows = source.read_text().split('Animations[] = {', 1)[1].split('};', 1)[0]
    return [(int(forward), int(forward)+int(returning)) for forward, returning in
            re.findall(r'\{\d+, (\d+), (\d+), \d+\}', rows)]


def pack(output, platform, forward, sources):
    offsets, frames = [0], bytearray()
    for path in sources:
        with Image.open(path) as src:
            image=src.convert('RGBA')
        assert image.size==(320,240),path
        box=image.getbbox()
        assert box and box[3]-box[1]<=64,path
        sprite=image.crop(box)
        frames.extend(struct.pack('<4H', *box[:2], *sprite.size))
        frames.extend(sprite.tobytes())
        offsets.append(len(frames))
    encoded=struct.pack('<4sHH', b'RDS1', forward, len(sources))
    encoded+=struct.pack(f'<{len(offsets)}I', *offsets)+frames
    (output/f'subtitle-{platform:02d}.bin').write_bytes(encoded)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('frames',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    clips=frame_records()
    assert len(clips)==12
    args.output.mkdir(parents=True,exist_ok=True)
    first=args.frames/'00/000.png'
    for platform,(forward,count) in enumerate(clips):
        folder=args.frames/f'{platform:02d}'
        sources=[folder/f'{i:03d}.png' for i in range(count)]
        assert len(list(folder.glob('[0-9][0-9][0-9].png')))==count,folder
        pack(args.output,platform,forward,sources)
    pack(args.output,len(clips),1,[first])
    print(f'Packed {sum(count for _,count in clips)} RGBA poses over {len(clips)} shared platform clocks')


if __name__=='__main__':
    main()
