#!/usr/bin/env python3
"""Overlay the explicitly cooked RD menu and intro art on an existing MPK1."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[1]


def index(stream):
    magic, count, size = struct.unpack('<4sII', stream.read(12))
    if magic != b'MPK1' or not 0 < count <= 200000:
        raise ValueError('Invalid asset pack header')
    rows = [struct.unpack('<3I', stream.read(12)) for _ in range(count)]
    names = stream.read(size)
    result = {}
    for start, offset, length in rows:
        name = names[start:names.index(0, start)].decode()
        if name in result:
            raise ValueError('Duplicate asset ' + name)
        result[name] = (offset, length)
    if list(result) != sorted(result):
        raise ValueError('Unsorted asset pack')
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--base', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--license-scroll', type=Path, help='Output of configure_rd_license_headers.py --scrolling --convert')
    args = parser.parse_args()
    overlays = {}
    for folder in ['rd-title-logo', 'rd-title-crt', 'rd-labels', 'rd-cups', 'rd-intro', 'rd-settings-text', 'rd-unlock-text', 'rd-rules-text', 'rd-graphics-text']:
        for path in (ROOT / 'build' / folder / 'textures').glob('*.t3x'):
            name = 'textures/' + path.name
            if name in overlays:
                raise ValueError('Duplicate overlay ' + name)
            overlays[name] = path
    record = ROOT / 'build/menu-record-assets/textures/ui_menu_record_class_4.t3x'
    if record.is_file():
        overlays['textures/' + record.name] = record
    expected = int(record.is_file()) + int((ROOT/'build/rd-title-crt/textures/ui_title_crt_mask.t3x').is_file()) + len(json.loads((ROOT/'build/rd-labels/receipt.json').read_text())) + len(json.loads((ROOT/'build/rd-cups/receipt.json').read_text())) + 1
    logo_receipt = ROOT/'build/rd-title-logo/receipt.json'
    if logo_receipt.is_file():
        expected += len(json.loads(logo_receipt.read_text())['files'])
    settings_receipt = ROOT/'build/rd-settings-text/receipt.json'
    if settings_receipt.is_file():
        expected += len(json.loads(settings_receipt.read_text())['files'])
    unlock_receipt = ROOT/'build/rd-unlock-text/receipt.json'
    if unlock_receipt.is_file():
        expected += len(json.loads(unlock_receipt.read_text())['files'])
    rules_receipt = ROOT/'build/rd-rules-text/receipt.json'
    if rules_receipt.is_file():
        expected += len(json.loads(rules_receipt.read_text())['files'])
    graphics_receipt = ROOT/'build/rd-graphics-text/receipt.json'
    if graphics_receipt.is_file():
        expected += len(json.loads(graphics_receipt.read_text())['files'])
    if len(overlays) != expected:
        raise ValueError('Incomplete generated Retro Deluxe menu assets')
    if args.license_scroll:
        stage = args.license_scroll
        cards = json.loads((stage/'receipt.json').read_text())
        if not cards['assetsConverted'] or cards['resultGridPixelsUnchanged'] or len(cards['panels']) != 10:
            raise ValueError('Expected ten blank license panels')
        for card in cards['panels']:
            path = card['path']
            overlays[path] = stage/path
            for prefix in ('ngc', 'gc'):
                overlays[path.replace('.t3x', f'_{prefix}.t3x')] = stage/path
        overlays['textures/ui_license_scroll.t3x'] = stage/'textures/ui_license_scroll.t3x'
    temporary = args.output.with_suffix('.tmp')
    with args.base.open('rb') as original:
        baseline = index(original)
        baseline = {name: record for name, record in baseline.items()
                    if not name.startswith(('textures/ui_rd_label_', 'textures/ui_rd_cup_',
                                             'textures/ui_title_scene', 'textures/ui_title_blur_scene'))}
        names = sorted(set(baseline) | set(overlays))
        strings = b''.join(name.encode() + b'\0' for name in names)
        offset = (12 + 12 * len(names) + len(strings) + 31) & ~31
        name_offset = 0
        rows = []
        for name in names:
            size = overlays[name].stat().st_size if name in overlays else baseline[name][1]
            rows.append((name_offset, offset, size))
            name_offset += len(name.encode()) + 1
            offset += (size + 31) & ~31

        def payload(name):
            if name in overlays:
                return overlays[name].read_bytes()
            offset, size = baseline[name]
            original.seek(offset)
            result = original.read(size)
            if len(result) != size:
                raise ValueError('Truncated baseline ' + name)
            return result

        args.output.parent.mkdir(parents=True, exist_ok=True)
        with temporary.open('wb') as output:
            output.write(struct.pack('<4sII', b'MPK1', len(names), len(strings)))
            for row in rows:
                output.write(struct.pack('<3I', *row))
            output.write(strings)
            output.write(bytes((-output.tell()) % 32))
            for name in names:
                data = payload(name)
                output.write(data)
                output.write(bytes((-len(data)) % 32))
    temporary.replace(args.output)
    receipt = dict(base_sha256=hashlib.sha256(args.base.read_bytes()).hexdigest(),
                   sha256=hashlib.sha256(args.output.read_bytes()).hexdigest(),
                   entries=len(names), overlays=sorted(overlays))
    args.output.with_suffix('.json').write_text(json.dumps(receipt, indent=2) + '\n')
    print('PASS shared menu assets', len(names), 'entries', len(overlays), 'overlays')


if __name__ == '__main__':
    main()
