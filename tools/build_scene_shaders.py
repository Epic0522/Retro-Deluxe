"""Build the scene, effects and derived Mii shaders as one validated unit."""
from pathlib import Path
import subprocess
import tempfile

from devkitpro import tool
from mii_shader import variant
from shader_outputs import check, check_binary


def build(root):
    output = root / 'build'
    output.mkdir(exist_ok=True)
    scene = (root / 'src/mkw.v.pica').read_text()
    effect = (root / 'src/effect.v.pica').read_text()
    mii = variant(scene)
    paths = [check(source) for source in (scene, effect, mii)]
    with tempfile.TemporaryDirectory(prefix='scene-shaders-', dir=output) as temporary:
        temporary = Path(temporary)
        mii_path = temporary / 'mii.v.pica'
        mii_path.write_text(mii)
        binary = temporary / 'mkw.shbin'
        subprocess.run([
            str(tool('picasso')), '-o', str(binary),
            str(root / 'src/mkw.v.pica'), str(root / 'src/effect.v.pica'),
            str(mii_path),
        ], check=True)
        raw = binary.read_bytes()
        uniform_counts = check_binary(raw)
        header = (
            '#pragma once\n#include <cstdint>\n'
            'alignas(4) static const uint8_t mkw_shader[]={'
            + ','.join(map(str, raw)) + '};\n'
        )
        # Publish only after the derived variant and compiled ABI both pass.
        (output / 'mii.v.pica').write_text(mii)
        (output / 'mkw.shbin').write_bytes(raw)
        (output / 'shader_data.hpp').write_text(header)
    return dict(outputPaths=paths, uniformCounts=uniform_counts)


if __name__ == '__main__':
    print(build(Path(__file__).resolve().parents[1]))
