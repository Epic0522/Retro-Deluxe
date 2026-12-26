"""Check the native light-map preview bridge against its transition endpoints."""
import sys
from pathlib import Path
import numpy as np
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
from course_preview_light import GeneratedLightMaps

archive = 'Race/Course/rd_dx_113_0.szs'
a = np.eye(4, dtype=np.float32)
b = np.array([[0, -1, 0, 0], [1, 0, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]], dtype=np.float32)
first = GeneratedLightMaps(archive)
endpoint = GeneratedLightMaps(archive)
try:
    from_maps = first.sample(a, 0).copy()
    to_maps = endpoint.sample(b, 0).copy()
    assert from_maps.shape == (2, 32, 32, 4)
    assert np.all(from_maps[:, :, :, 3] == 255)
    np.testing.assert_array_equal(first.sample(a, 1), from_maps)
    np.testing.assert_array_equal(first.sample(b, 5), from_maps)
    expected = ((from_maps.astype(np.uint16) * 4 + to_maps + 2) // 5).astype(np.uint8)
    np.testing.assert_array_equal(first.sample(b, 6), expected)
    np.testing.assert_array_equal(first.sample(b, 10), to_maps)
    np.testing.assert_array_equal(first.sample(b, 11), to_maps)
    print('PASS production light-map bridge, paired maps and five-tick byte transitions')
finally:
    first.close()
    endpoint.close()
