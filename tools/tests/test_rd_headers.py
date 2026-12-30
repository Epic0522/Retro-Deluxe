"""Offline RD header checks. No prepared game headers or course data needed."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import rd_headers
import rd_stock_headers
import rd_ui_headers


class HeaderTests(unittest.TestCase):
    def test_recipe_outputs_and_converter_coverage(self):
        manifest = json.loads((ROOT / 'config/generated-inputs.json').read_text())['files']
        names = {Path(k).name for k in manifest}
        self.assertEqual(len(names), 74)
        self.assertEqual(len(names.difference(rd_headers.SLOT_HEADERS)), 69)
        with tempfile.TemporaryDirectory() as d:
            out = Path(d)
            rd_headers.metadata(ROOT, out, names)
            # The catalog exporter also emits the versioned native save table.
            generated = {path.name for path in out.iterdir()} & names
            self.assertEqual(len(generated), 6)
            for name in generated:
                self.assertTrue(rd_headers.matches((out / name).read_bytes(), manifest['mkw/' + name]), name)
            self.assertEqual(len(generated | rd_stock_headers.NAMES | rd_ui_headers.NAMES | rd_headers.LIGHTS), 23)

    def test_invalid_candidate_stays_out_and_replaced_file_is_saved(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            target = root / 'headers/mkw'
            source = root / 'input'
            for path in (target, source, root / 'config', root / 'project'):
                path.mkdir(parents=True)
            name = 'menu_record_text.inc'
            (root / 'project/rd-header-layout.json').write_text('{}')
            pin = hashlib.sha256(b'expected\n').hexdigest()
            (root / 'config/generated-inputs.json').write_text(json.dumps({
                'files': {'mkw/' + name: {'sha256': pin}}}))
            (target / name).write_bytes(b'old')
            (source / name).write_bytes(b'bad')
            with self.assertRaises(ValueError):
                rd_headers.repair(target.parent, source, root=root)
            self.assertEqual((target / name).read_bytes(), b'old')
            (source / name).write_bytes(b'expected\r\n')
            rd_headers.repair(target.parent, source, root=root)
            self.assertEqual((target / name).read_bytes(), b'expected\r\n')
            backups = list((root / 'build').glob('previous-headers-*'))
            self.assertEqual(len(backups), 1)
            self.assertEqual((backups[0] / name).read_bytes(), b'old')


if __name__ == '__main__':
    unittest.main()
