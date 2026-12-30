"""Test RD header recipes. RD_WII_ROOT optionally points to a local fresh Wii cook."""
import hashlib
import json
import os
from pathlib import Path
import struct
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import rd_stock_headers as stock


def sample_font():
    def section(tag, payload):
        return struct.pack('>4sI', tag, len(payload) + 8) + payload

    def cmap(first, last, mode, *values):
        data = struct.pack('>HHH2xI', first, last, mode, 0)
        return section(b'CMAP', data + struct.pack(f'>{len(values)}H', *values))

    widths = struct.pack('>HHI', 0, 2, 0) + bytes([255, 9, 8, 0, 8, 9, 2, 7, 10])
    body = (section(b'CWDH', widths) + cmap(65, 65, 0, 0)
            + cmap(66, 67, 1, 1, 0xffff) + cmap(0, 0xffff, 2, 1, 68, 2))
    return struct.pack('>4sHHIHH', b'RFNT', 0xfeff, 0x104, len(body) + 16, 16, 4) + body


class StockHeaders(unittest.TestCase):
    def assert_pinned(self, name, text):
        files = json.loads((ROOT / 'config/generated-inputs.json').read_text(encoding='utf-8'))['files']
        pin = files[f'mkw/{name}']
        self.assertEqual(len(text.encode()), pin['bytes'])
        self.assertEqual(hashlib.sha256(text.encode()).hexdigest(), pin['sha256'])

    def test_draw_policies_without_meshes(self):
        for name in sorted(stock.DRAW_HEADERS):
            with self.subTest(name=name):
                text = stock.draw_policy(name, ROOT)
                self.assert_pinned(name, text)
                self.assertEqual(stock.repair(name, 'stale local ranges', ROOT), text)

    def test_reject_invalid_ranges(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / 'project/rd-draw-policy.json'
            path.parent.mkdir()
            model = dict(course=0, vertices=6, indices=6, phase=[[0, 3], [3, 6]], road=[[0, 4, 2]])
            path.write_text(json.dumps(dict(models=[model])), encoding='utf-8')
            for name in stock.DRAW_HEADERS:
                with self.subTest(name=name), self.assertRaisesRegex(ValueError, 'Invalid draw range'):
                    stock.draw_policy(name, Path(temp))

    def test_font_metrics_and_advance_padding(self):
        with tempfile.TemporaryDirectory() as temp:
            font = Path(temp) / 'assets/race-ui/Font/kart_kanji_font.brfnt'
            font.parent.mkdir(parents=True)
            font.write_bytes(sample_font())
            self.assertEqual(stock.font_metrics(font), {65: (-1, 9, 8), 66: (0, 8, 9), 68: (2, 7, 10)})
            source = '{"name_glyph_0041","A",9.0f,9.0f,0.56250000f,0.56250000f,"A",0,0,1024},\r\n'
            expected = '{"name_glyph_0041","A",8.00000000f,9.0f,1.00000000f,0.56250000f,"A",0,0,512},\n'
            self.assertEqual(stock.repair('menu_name_glyphs.hpp', source, Path(temp)), expected)
            font.write_bytes(sample_font()[:-1])
            with self.assertRaises(ValueError):
                stock.font_metrics(font)

    def test_lakitu_keeps_local_values(self):
        arrow = 'inline constexpr unsigned LakituReverseArrowSubmesh=4;\n'
        lap = 'inline constexpr unsigned LakituLapNumberSubmesh=6;\n'
        text = stock.repair('lakitu_assets.hpp', arrow + lap + '}\n', ROOT)
        self.assertTrue(text.startswith(lap + '// Native board_reverse'))
        self.assertTrue(text.endswith(arrow + '}\n'))
        self.assertEqual(stock.repair('lakitu_assets.hpp', text, ROOT), text)

    def test_voice_float_format(self):
        source = """
inline constexpr int Range[1][2][1][2]={{{{3,4}},{{5,6}}}};
inline constexpr int Remap[1][2][1]={{{0},{-1}}};
inline constexpr int Priority[1][2]={{0,1}};
inline constexpr float Volume3D[1]={0.20000000298023224f};
inline constexpr float Volume2D[1]={1.000000000000f};
inline constexpr int Goal[1]={2};
"""
        text = stock.repair('race_voice_tables.hpp', source, ROOT)
        self.assertIn('Volume3D[1] = {0.200000003f};', text)
        self.assertIn('Volume2D[1] = {1.0f};', text)
        self.assertIn('{{3,4}},\n  {{5,6}}', text)
        self.assertEqual(stock.repair('race_voice_tables.hpp', text, ROOT), text)

    def test_trig_preserves_all_rows(self):
        source = ('namespace mkw::ef {\ninline constexpr float SinCosTable[257][4]={'
                  + ','.join('{%d,0,0,0}' % i for i in range(257)) + '};\n}\n')
        text = stock.repair('nw4r_sin_table.hpp', source, ROOT)
        self.assertEqual(text.count('    {'), 257)
        self.assertIn('    {256,0,0,0},\n};', text)
        with self.assertRaisesRegex(ValueError, 'table length'):
            stock.repair('nw4r_sin_table.hpp', source.replace('{0,0,0,0},', ''), ROOT)

    def test_reject_unknown_inputs(self):
        for name in (stock.NAMES - stock.DRAW_HEADERS) | {'unknown.hpp'}:
            with self.subTest(name=name), self.assertRaises(ValueError):
                stock.repair(name, 'unrecognized', ROOT)

    @unittest.skipUnless(os.environ.get('RD_WII_ROOT'), 'requires a local Wii cook')
    def test_local_cook_matches_manifest(self):
        base = Path(os.environ['RD_WII_ROOT'])
        for name in sorted(stock.NAMES - stock.DRAW_HEADERS):
            with self.subTest(name=name):
                source = (base / 'include/mkw' / name).read_text(encoding='utf-8')
                text = stock.repair(name, source, base)
                self.assert_pinned(name, text)
                self.assertEqual(stock.repair(name, text, base), text)
