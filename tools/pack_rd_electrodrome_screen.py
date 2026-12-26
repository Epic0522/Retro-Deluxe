#!/usr/bin/env python3
"""Append the Electrodrome texture-pattern asset to RD's existing resources.pak."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct

from pack_rd_shared import index


def align(value):
    return (value + 31) & ~31


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--manifest', type=Path, required=True)
    parser.add_argument('--pattern', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    release = json.loads(args.manifest.read_text())
    expected = next(row for row in release['files'] if row['path'].endswith('/resources.pak'))
    source = args.manifest.parent / expected['path']
    pattern = json.loads((args.pattern / 'pattern-receipt.json').read_text())
    name = pattern['relative']
    if name != 'models/rd_dx_130_1_000.pat':
        raise ValueError('Unexpected Electrodrome sidecar name')
    payload = (args.pattern / name).read_bytes()
    if len(payload) != pattern['bytes'] or sha256(payload).hexdigest() != pattern['sha256']:
        raise ValueError('Electrodrome pattern does not match its cook receipt')
    if source.stat().st_size != expected['bytes'] or args.output.exists():
        raise ValueError('Incorrect resources baseline or an existing output')
    args.output.parent.mkdir(parents=True, exist_ok=True)
    temporary = args.output.with_name(args.output.name + '.stage')
    if not temporary.parent.is_dir() or temporary.exists():
        raise ValueError('An earlier staging file already exists')
    try:
        with source.open('rb') as original:
            existing = index(original)
            if name in existing:
                raise ValueError('resources.pak already contains Electrodrome PAT0')
            first = min(offset for offset, length in existing.values())
            names = sorted((*existing, name))
            strings = b''.join(n.encode() + b'\0' for n in names)
            header_end = align(12 + 12 * len(names) + len(strings))
            records = {n: (offset + header_end - first, length)
                       for n, (offset, length) in existing.items()}
            old_end = header_end + expected['bytes'] - first
            records[name] = (align(old_end), len(payload))
            end = records[name][0] + align(len(payload))
            if end >= 1 << 31:
                raise ValueError('resources.pak exceeds the seek range')
            original.seek(0)
            old_digest = sha256(original.read(first))
            digest = sha256()
            with temporary.open('xb') as out:
                def write(block):
                    if out.write(block) != len(block):
                        raise IOError('Short resources write')
                    digest.update(block)

                write(struct.pack('<4sII', b'MPK1', len(names), len(strings)))
                string_offset = 0
                for n in names:
                    write(struct.pack('<III', string_offset, *records[n]))
                    string_offset += len(n.encode()) + 1
                write(strings)
                write(bytes(header_end - out.tell()))
                while block := original.read(8 * 1024 * 1024):
                    old_digest.update(block)
                    write(block)
                if out.tell() != old_end or old_digest.hexdigest() != expected['sha256']:
                    raise ValueError('resources baseline does not match its release manifest')
                write(bytes(align(old_end) - old_end))
                write(payload)
                write(bytes(align(len(payload)) - len(payload)))
                if out.tell() != end:
                    raise IOError('Incorrect resources output length')
        with temporary.open('rb') as assembled:
            if index(assembled) != records:
                raise ValueError('Incorrect resources output index')
        temporary.replace(args.output)
    finally:
        temporary.unlink(missing_ok=True)
    receipt = dict(passed=True, bytes=end, sha256=digest.hexdigest(), sourceSHA256=expected['sha256'],
                   sourceTitleVersion=release['titleVersion'], sourceEntries=len(existing),
                   newEntries={name: pattern['sha256']}, forwardedBytes=expected['bytes'] - first)
    args.output.with_suffix('.json').write_text(json.dumps(receipt, indent=2) + '\n')
    print('PASS Electrodrome PAT0 added to resources.pak', end, digest.hexdigest())


if __name__ == '__main__':
    main()
