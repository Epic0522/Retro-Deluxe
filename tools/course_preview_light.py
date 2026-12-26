"""Stream the production generated-light textures for one preview course."""
import hashlib
from pathlib import Path
import struct
import subprocess
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
SOURCES = ('tools/course_preview_light.cpp', 'src/retail_lighting.cpp',
           'include/mkw/retail_lighting.hpp', 'include/mkw/course_lighting.hpp',
           'include/mkw/light_texture_blend.hpp', 'include/mkw/math.hpp')


class GeneratedLightMaps:
    def __init__(self, archive):
        work = ROOT / 'build/course-preview-host'
        work.mkdir(parents=True, exist_ok=True)
        binary = work / 'generated-light-maps'
        stamp = work / 'generated-light-maps.sha256'
        signature = hashlib.sha256(b''.join((ROOT / path).read_bytes() for path in SOURCES)).hexdigest()
        if not binary.is_file() or not stamp.is_file() or stamp.read_text() != signature:
            subprocess.run(['clang++', '-std=c++23', '-O2', '-Iinclude', SOURCES[0], SOURCES[1],
                            '-o', str(binary)], cwd=ROOT, check=True)
            stamp.write_text(signature)
        self.process = subprocess.Popen([str(binary), archive], stdin=subprocess.PIPE,
                                        stdout=subprocess.PIPE, stderr=subprocess.PIPE)

    def sample(self, view, tick):
        request = struct.pack('<I9f', int(tick), *np.asarray(view)[:3, :3].reshape(-1))
        try:
            self.process.stdin.write(request)
            self.process.stdin.flush()
            data = bytearray()
            while len(data) < 8192:
                chunk = self.process.stdout.read(8192 - len(data))
                if not chunk:
                    raise RuntimeError('Generated light bridge ended before its complete texture pair')
                data.extend(chunk)
        except (BrokenPipeError, RuntimeError) as error:
            self.close()
            raise RuntimeError('Generated light preview failed') from error
        return np.frombuffer(data, np.uint8).reshape(2, 32, 32, 4)

    def close(self):
        if self.process is None:
            return
        self.process.stdin.close()
        try:
            self.process.wait(timeout=2)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait()
        self.process.stdout.close()
        self.process.stderr.close()
        self.process = None
