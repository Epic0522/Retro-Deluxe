"""Resolve pre-rendered course Mii images before encoding the object bank.

Manifest: {"version":1,"textures":[{"course":"ridgehighway_course",
"resource":"ridgemii00","texture":"Mii_Faces_dummy","image":"head.png"}]}.
Resource and texture names are exact BRRES names, not case-folded filenames.
Only selected-course images are opened; original archives remain read-only.
"""
import hashlib
import json
from pathlib import Path
from PIL import Image


def load_course_mii_textures(manifest, course):
    if manifest is None:
        return {}, []
    manifest = Path(manifest).resolve()
    data = json.loads(manifest.read_text())
    if data.get('version') != 1 or not isinstance(data.get('textures'), list):
        raise ValueError('Invalid course Mii texture manifest')
    result, inputs = {}, [manifest]
    for row in data['textures']:
        if row['course'] != course:
            continue
        resource, texture = row['resource'], row['texture']
        image = (manifest.parent / row['image']).resolve()
        if 'imageSha256' in row and hashlib.sha256(image.read_bytes()).hexdigest() != row['imageSha256']:
            raise ValueError(f'Mii image hash mismatch: {image}')
        if 'sourceBrresSha256' in row:
            source = Path(row['sourceBrres'])
            expected = manifest.parent.parent / 'assets/courses' / course / (resource + '.brres')
            if source.resolve() != expected.resolve() or hashlib.sha256(source.read_bytes()).hexdigest() != row['sourceBrresSha256']:
                raise ValueError(f'Mii source BRRES mismatch: {course}/{resource}')
            reference = Path(row['proof']['referenceBrres'])
            if hashlib.sha256(reference.read_bytes()).hexdigest() != row['proof']['referenceBrresSha256']:
                raise ValueError(f'Mii reference BRRES mismatch: {reference}')
        textures = result.setdefault(resource, {})
        if texture in textures:
            raise ValueError(f'Duplicate Mii texture: {course}/{resource}/{texture}')
        with Image.open(image) as im:
            if im.mode != 'RGBA' or not all(8 <= n <= 256 and n & (n-1) == 0 for n in im.size):
                raise ValueError(f'Mii image requires power-of-two RGBA dimensions 8..256: {image}')
            im.load()
        textures[texture] = image
        inputs.append(image)
    return result, inputs
