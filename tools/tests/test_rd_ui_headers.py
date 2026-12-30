"""UI header conversion tests. Set RD_WII_ROOT for a local Wii cook comparison."""
import hashlib
import json
import os
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import rd_stock_headers
import rd_ui_headers as ui


class UiHeaderTests(unittest.TestCase):
    def test_reject_unrecognized_layouts(self):
        with patch.object(rd_stock_headers, 'font_metrics', return_value={}):
            for name in ui.NAMES | {'unknown.hpp'}:
                with self.subTest(name=name), self.assertRaises(ValueError):
                    ui.repair(name, 'invalid', ROOT)

    def test_movie_conversion(self):
        source = """UiMovieStreams[]={
{"movies/class_top.gmv",512,256,17,59.94000000f},
};
struct UiMovieRegionInfo {};
UiMovieRegions[]={
{"example"},
};
"""
        text = ui.repair('menu_movie_assets.hpp', source, ROOT)
        self.assertEqual(text.count('{"movies/class_top.gmv",256,128,9,29.97000000f},'), 2)
        self.assertEqual(text.count('movies/rd_new_courses_'), 5)
        self.assertEqual(text.count('movies/rd_new_cups_'), 3)
        self.assertIn('#include <mkw/rd_battle_movie_regions.inc>', text)

    def test_flow_atlas(self):
        source = ('inline constexpr FlowGlyph FlowAwardGlyphs[]={};\n'
                  'inline constexpr FlowFont FlowAwardFont{};\n')
        widths = {i: (-1, 10, 11) for i in range(32, 127)}
        with patch.object(rd_stock_headers, 'font_metrics', return_value=widths):
            text = ui.repair('race_flow_layout.hpp', source, ROOT)
        self.assertIn('{char16_t(32),1,1,10,-1,11}', text)
        self.assertIn('{char16_t(74),1,54,10,-1,11}', text)
        self.assertEqual(text.count('char16_t('), 95)

    def test_caption_padding(self):
        source = '{"menu_record_class_0","textures/example.t3x"},\n'
        text = ui.repair('menu_record_text.inc', source, ROOT)
        self.assertTrue(text.startswith(source))
        self.assertIn('159.f,28.f,0.621093750f,0.875000000f,"200cc Trophy: ",0,33,32768', text)

    @unittest.skipUnless(os.environ.get('RD_WII_ROOT'), 'requires a local Wii UI cook')
    def test_local_cook_matches_manifest(self):
        base = Path(os.environ['RD_WII_ROOT'])
        manifest = json.loads((ROOT / 'config/generated-inputs.json').read_text(encoding='utf-8'))
        metrics = rd_stock_headers.font_metrics(base / 'assets/race-ui/Font/kart_kanji_font.brfnt')
        with patch.object(rd_stock_headers, 'font_metrics', return_value=metrics):
            for name in sorted(ui.NAMES):
                with self.subTest(name=name):
                    source = (base / 'include/mkw' / name).read_text(encoding='utf-8')
                    output = ui.repair(name, source, ROOT).encode()
                    expected = manifest['files']['mkw/' + name]['sha256']
                    self.assertEqual(hashlib.sha256(output).hexdigest(), expected)


if __name__ == '__main__':
    unittest.main()
