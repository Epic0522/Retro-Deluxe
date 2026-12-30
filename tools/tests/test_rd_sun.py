"""Offline checks for per-course solar directions."""
import json
import math
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from rd_sun import resolve, sky_disks


class SunTests(unittest.TestCase):
    def setUp(self):
        self.sun = dict(id=0x6f, position=[50, 500, 0], index=7, presence=1, scale=[1]*3)
        self.kmp = dict(GOBJ=dict(records=[self.sun]),
                        ENPT=dict(records=[dict(position=[0, 0, 0]), dict(position=[100, 60, 0])]))
        self.hashes = {'course.kmp':'a', 'sun.brres':'b'}

    def test_object_tracks_its_index(self):
        light = resolve('slot', self.kmp, self.hashes, [])
        self.assertEqual((light['origin'], light['objectIndex']), ('object', 7))
        self.assertEqual(light['center'], [50, 30, 0])
        self.assertEqual(light['position'], self.sun['position'])

    def test_reviewed_source_requires_matching_files(self):
        audit = [dict(kind='celestial', kmpSha256='a', objectIndex=7, center=[0]*3,
                      position=[50, 500, 0], sources=[dict(path='dir/sun.brres', sha256='b')])]
        self.assertEqual(resolve('slot', self.kmp, self.hashes, audit)['origin'], 'reviewed')
        self.hashes['course.kmp'] = 'c'
        self.assertEqual(resolve('slot', self.kmp, self.hashes, audit)['origin'], 'object')

    def test_disk_in_sky(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d)/'model.json'
            vertices = [0, 400, 0] + [0]*11 + [100, 600, 0] + [0]*11
            model = dict(shapes=[dict(texture=0, vertices=vertices)])
            path.write_text(json.dumps(dict(models=[model], textures=[dict(name='Sun_Disk')])))
            light = resolve('slot', self.kmp, self.hashes, [], sky_disks(path))
        self.assertEqual(light['origin'], 'sky')
        self.assertEqual(light['position'], [50, 500, 0])
        self.assertEqual(light['objectIndex'], -1)

    def test_hidden_and_competing_suns_use_stable_fallback(self):
        self.sun['presence'] = 0
        first = resolve('slot', self.kmp, self.hashes, [])
        self.assertEqual(first['origin'], 'random')
        self.assertTrue(all(math.isfinite(x) for x in first['position']))
        self.assertGreater(first['position'][1], first['center'][1])
        self.sun['presence'] = 1
        self.kmp['GOBJ']['records'].append(dict(self.sun, position=[700, 500, 0], index=2))
        second = resolve('another', self.kmp, self.hashes, [])
        self.assertEqual(first['position'], second['position'])
        self.hashes['course.kmp'] = 'changed'
        self.assertNotEqual(first['position'], resolve('slot', self.kmp, self.hashes, [])['position'])


if __name__ == '__main__':
    unittest.main()
