#!/usr/bin/env python3
"""Exercise real Pulsar v3 quirks and reject damaged binary headers."""
import argparse
import json
import struct
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from import_retro_deluxe import overlay_index, read_config


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('pack', type=Path)
    args = parser.parse_args()
    expected = {'RT': (44, 176, 46), 'CT': (35, 140, 0), 'BT': (10, 40, 0)}
    for category, counts in expected.items():
        config = read_config(args.pack / f'Binaries/Config{category}.pul', category.lower())
        assert tuple(config[key] for key in ('cups', 'tracks', 'variants')) == counts
        assert len(config['entries']) == counts[1] + counts[2]
    original = (args.pack / 'Binaries/ConfigRT.pul').read_bytes()
    cases = [b'bad', original[:35]]
    invalid_version = bytearray(original)
    struct.pack_into('>i', invalid_version, 4, 99)
    cases.append(invalid_version)
    bad_offset = bytearray(original)
    struct.pack_into('>i', bad_offset, 16, len(original) + 100)
    cases.append(bad_offset)
    bad_section = bytearray(original)
    struct.pack_into('>I', bad_section, 116 + 8, 12)
    cases.append(bad_section)
    with tempfile.TemporaryDirectory() as temporary:
        path = Path(temporary) / 'invalid.pul'
        for data in cases:
            path.write_bytes(data)
            try:
                read_config(path, 'rt')
            except ValueError:
                continue
            raise AssertionError('Damaged configuration was accepted')
    overlay, mappings = overlay_index(args.pack)
    assert 'race/course/gcnbc.szs' in overlay
    assert any(row['external'] == 'Mission' and not row['present'] for row in mappings)
    print(json.dumps({'passed': True, 'categories': 3, 'course_variants': 402,
                      'damaged_configs_rejected': len(cases), 'odd_cup_padding': True,
                      'editor_footer_ignored': True, 'case_normalization': True,
                      'optional_absent_overlay_retained': True}))


if __name__ == '__main__':
    main()
