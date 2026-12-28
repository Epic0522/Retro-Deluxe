"""Run with python3 tools/tests/test_rd_slots.py. No game data or network needed."""
import csv
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import rd_slots as slots


class SlotTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.csv = Path(folder.name) / 'slots.csv'
        self.src = self.csv.parent / 'local file.szs'
        self.src.touch()

    def test_blank_template(self):
        slots.template(self.csv)
        with self.csv.open(encoding='utf-8-sig') as stream:
            rows = list(csv.DictReader(stream))
        self.assertEqual(len(rows), 442)
        self.assertEqual(len({row['key'] for row in rows}), len(rows))
        self.assertTrue(all(not row['file'] and not row['label'] for row in rows))
        with self.assertRaises(FileExistsError):
            slots.template(self.csv)
        self.assertEqual(slots.read_slots(self.csv), {})
        profile, active = slots.configure({})
        self.assertEqual(active, [])
        self.assertEqual(set(profile['RaceCourseNames']), {'Empty'})

    def test_variant_without_primary_and_arena(self):
        self.csv.write_text('key,file,label\ndx:21:2,local file.szs,"Test, A"\nbt:0:0,local file.szs,\n')
        selected = slots.read_slots(self.csv)
        self.assertEqual(selected['bt:0:0']['file'], str(self.src.resolve()))
        profile, active = slots.configure(selected)
        self.assertEqual({e['key'] for e in active}, set(selected))
        self.assertEqual(profile['RaceCourseNames'][21], 'Test, A')
        self.assertEqual(profile['slot_platforms'][21], 1)
        self.assertEqual(profile['CourseVariantNames'][208], 'local file')
        self.assertEqual(profile['RaceCoursePreviewIndices'][21], -1)
        self.assertFalse(profile['PreferredCourseVariants'])

    def test_invalid_mapping(self):
        for line in ('dx:161:0,local file.szs,', 'bad,,', 'dx:11:0,missing.szs,',
                     'dx:11:0,,orphan', 'dx:11:0,slots.csv,', 'dx:11:0,,\ndx:11:0,,',
                     'dx:11:0,local file.szs,A,B'):
            with self.subTest(line=line), self.assertRaises(ValueError):
                self.csv.write_text('key,file,label\n' + line + '\n')
                slots.read_slots(self.csv)


if __name__ == '__main__':
    unittest.main()
