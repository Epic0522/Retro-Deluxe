"""Check actual primary-EnvCamera GMDLs and the preview vertex entry point."""
import json
from pathlib import Path
import sys
import moderngl
import numpy as np
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
from course_preview_gpu import VERTEX, matrix_bytes
from race_map_bake import Part, course_path

context = moderngl.create_standalone_context(require=330)
framebuffer = context.simple_framebuffer((1, 1))
framebuffer.use()
program = context.program(vertex_shader=VERTEX, varyings=['texcoord', 'texcoord1'])
rng = np.random.default_rng(32)
count = 128
normals = rng.normal(size=(count, 3)).astype('f4')
uv = rng.uniform(size=(count, 2)).astype('f4')
uv1 = rng.uniform(size=(count, 2)).astype('f4')
fields = dict(position=np.zeros((count, 3), 'f4'), normal=normals, uv=uv, uv1=uv1,
              color=np.ones((count, 4), 'f4'), bone=np.full((count, 1), -1, 'f4'))
active = [(name, values) for name, values in fields.items() if name in program]
buffer = context.buffer(np.concatenate([values for name, values in active], axis=1).tobytes())
vao = context.vertex_array(program, [(buffer, ' '.join(str(values.shape[1])+'f' for name, values in active),
                                     *[name for name, values in active])])
output = context.buffer(reserve=count * 16)
palette = context.texture((3, 1), 4, np.eye(4, dtype='f4')[:3].tobytes(), dtype='f4')
palette.use(2)
model = np.diag([1.7, .8, 2.3, 1]).astype('f4')
view = np.array([[0,0,1,0],[0,1,0,0],[-1,0,0,0],[0,0,0,1]], dtype='f4')
for name, value in [('model', model), ('view', view), ('projection', np.eye(4))]:
    if name in program:program[name].write(matrix_bytes(value))
for name, value in [('reflection', 1), ('primaryEnvironment', 1), ('palette', 2)]:
    if name in program:program[name]=value
if 'scroll' in program:program['scroll'].value=(0,0,0,0)
program['uvRows'].write(np.array([[1,0,0],[0,1,0],[1,0,0],[0,1,0]], 'f4').tobytes())
source_normal = normals @ np.linalg.inv((view @ model)[:3, :3])
source_normal /= np.linalg.norm(source_normal, axis=1, keepdims=True)
source_uv = np.column_stack([.5+.5*source_normal[:,0], .5-.5*source_normal[:,1], np.ones(count)])
part = Part(course_path('models/rd_bt_30_0_000.gmdl'))
shapes = [shape for model in json.loads((ROOT/'build/rd-courses/rd_bt_30_0/course/model.json').read_text())['models'] for shape in model['shapes']]
checked = 0
cursor = 0
submeshes = set()
for shape in shapes:
    start = cursor
    cursor += len(shape['vertices'])
    if shape['material'] != 'Cc_glass_tama':continue
    index = next(i for i, sub in enumerate(part.submeshes)
                 if sub[0] <= start and cursor <= sub[0] + sub[1])
    submeshes.add(index)
    assert part.reflections[index][0] == 32 and part.submeshes[index][11] & (1<<22)
    assert part.submeshes[index][2] >= 0 and part.tev_programs[index]
    rows = np.array(part.reflections[index][3:], 'f4').reshape(2,3)
    program['environmentRows'].write(rows.tobytes())
    vao.transform(output, mode=moderngl.POINTS, vertices=count)
    actual = np.frombuffer(output.read(), 'f4').reshape(count,4)
    expected = source_uv @ rows.T
    expected[:,1] = 1-expected[:,1]
    np.testing.assert_allclose(actual[:,:2], expected, atol=2e-6)
    np.testing.assert_allclose(actual[:,2:], uv1, atol=2e-6)
    checked += 1
assert checked == 3
print('PASS', checked, 'source shapes /', len(submeshes), 'actual merged GMDL submeshes and', count, 'nonuniform normal/view/SRT vertex samples each; UV1 preserved')
