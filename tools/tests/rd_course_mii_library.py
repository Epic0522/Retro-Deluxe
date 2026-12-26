#!/usr/bin/env python3
"""Check RD Mii pins and per-course cache keys without cooking assets."""
import hashlib, json, sys, tempfile
from pathlib import Path
from PIL import Image
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import cook_retro_deluxe as rd
from course_mii_textures import load_course_mii_textures

H=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
real_tools = rd.ROOT / 'tools'
tool_bytes = {n:(real_tools/n).read_bytes() for n in ('cook_model.py','cook_course_objects.py','cook_shape_morph.py')}
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp); (root/'project').mkdir(); (root/'tools').mkdir(); (root/'tools/course_mii_textures.py').write_text('v1')
    source=root/'assets/courses/rd_one/MiiObj01.brres';source.parent.mkdir(parents=True);source.write_bytes(b'brres')
    reference=root/'reference.brres';reference.write_bytes(b'reference')
    image=root/'atlas.png';Image.new('RGBA',(8,8),(1,2,3,4)).save(image)
    row={'course':'rd_one','resource':'MiiObj01','texture':'Mii_Faces_dummy','image':str(image),'imageSha256':H(image),'sourceBrres':str(source),'sourceBrresSha256':H(source),'proof':{'referenceBrres':str(reference),'referenceBrresSha256':H(reference)}}
    lib=root/'project/library.json';data={'version':1,'textures':[row]};lib.write_text(json.dumps(data));rd.ROOT=root;rd.MII_LIBRARY=lib
    for name,contents in tool_bytes.items(): (root/'tools'/name).write_bytes(contents)
    current,prior=rd.geometry_signatures();assert current and prior and current!=prior
    with (root/'tools/cook_model.py').open('ab') as f:f.write(b'\n# unrelated geometry change\n')
    changed,changed_prior=rd.geometry_signatures();assert changed!=current and changed_prior!=prior
    maps,_=load_course_mii_textures(lib,'rd_one');assert maps['MiiObj01']['Mii_Faces_dummy']==image.resolve()
    one=rd.mii_signature('rd_one');assert one and rd.mii_signature('rd_other')==''
    data['textures'].append({'course':'rd_other','unrelated':True});lib.write_text(json.dumps(data));assert rd.mii_signature('rd_one')==one
    for target in (source,reference,image):
        original=target.read_bytes();target.write_bytes(original+b'x')
        try:rd.mii_signature('rd_one');raise AssertionError('changed pin accepted')
        except ValueError:pass
        target.write_bytes(original)
    calls=[]
    def fake_cook(**kw):
        calls.append(kw)
        return {'resource':kw['archive'].stem,'model':kw['model'],'gmdl':kw['stem']+'_000','bank':kw['stem']}
    rd.cook_object_model=fake_cook
    original={'mesh':[{'name':'protected-road'}], 'sky':[{'name':'protected-sky'}], 'native_archive':{'keep':True},
              'objects':[{'resource':'MiiObj01','model':'MiiObj01','gmdl':'old','bank':'old'},
                         {'resource':'pocha','model':'pocha','gmdl':'shared-clr','bank':'shared-bank'}]}
    entry={'content':'rd_one','runtime_index':3,'category':'dx','name':'fixture'}
    updated=rd.apply_mii_library(entry,original,root/'stage',root/'work')
    assert len(calls)==1 and calls[0]['shared'] is False and calls[0]['texture_overrides']['Mii_Faces_dummy']==image.resolve()
    assert updated['objects'][1]==original['objects'][1] and updated['mesh']==original['mesh'] and updated['sky']==original['sky'] and updated['native_archive']==original['native_archive']
    assert original['objects'][0]['gmdl']=='old' and updated['objects'][0]['gmdl'].startswith('rrmii3_')
    data['textures'].append(row);lib.write_text(json.dumps(data))
    try:rd.mii_signature('rd_one');raise AssertionError('duplicate accepted')
    except ValueError:pass
print('PASS pinned source/reference/image, duplicate rejection, independent course cache keys')
