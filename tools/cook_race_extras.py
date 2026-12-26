#!/usr/bin/env python3
"""Generate race presentation includes from extracted Common and Font files."""
from pathlib import Path as P
import argparse, json, math, os, re, struct, subprocess
from tempfile import TemporaryDirectory
from PIL import Image
from cook_race_hud import font_strings
from cook_model import cook
from devkitpro import tool

root = P(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--assets', type=P, default=root/'assets')
parser.add_argument('--exporters', type=P, default=root/'build')
parser.add_argument('--out', type=P, default=root/'include/mkw')
args = parser.parse_args()
out = args.out
out.mkdir(parents=True, exist_ok=True)
font = args.assets/'race-ui/Font/kart_kanji_font.brfnt'
tmp = TemporaryDirectory()
w = P(tmp.name)

def export(name, source, *params):
    cmd = ['node', args.exporters/('export_'+name+'.mjs'), source, *params]
    return subprocess.run(cmd, check=True, text=True, stdout=subprocess.PIPE,
        env={**os.environ, 'MKW_SURFACE_ALBEDO':'1'}).stdout

def mesh(source, model, prefix, dest):
    folder = dest/'mesh'/prefix
    folder.mkdir(parents=True, exist_ok=True)
    export('brres', source, folder, model)
    path = folder/'model.json'
    data = json.loads(path.read_text())
    for shape in data['models'][0]['shapes']:
        shape['flags'] |= 8
    path.write_text(json.dumps(data))
    cook(folder, dest, prefix, preserve_vertices=(prefix=="jugem_lamp"))

source = args.assets/'common/jugem_lamp.brres'
mesh(source, 'lamp_model', 'jugem_lamp', w)
inventory = json.loads(export('driver', source, '--inventory', 'lamp_model'))
export('joints', source, w/'lamp.djnt', 'lamp_model', 'lamp_model,glow_model')
files=[w/'models/jugem_lamp_000.gmdl',*sorted((w/'textures').glob('*.t3x'))]
assert len(files)==6
data='''#pragma once
// Cooked from Race/Common jugem_lamp.brres with the normal GMDL and T3X loaders.
namespace mkw::pack {
inline bool readJudgeLamp(const char* path,std::vector<uint8_t>& out){
'''
for f in files:
 data+='    if(!std::strcmp(path,"'+f.relative_to(w).as_posix()+'")){\n        static constexpr uint8_t bytes[]={\n'
 b=f.read_bytes()
 for i in range(0,len(b),32):data+='            '+','.join(map(str,b[i:i+32]))+',\n'
 data+='        };out.assign(bytes,bytes+sizeof(bytes));return true;\n    }\n'
data+='    return false;\n}\n}\n'
d=inventory['clr0'][0]['matAnimations']
clr={a['materialName']:a['clrAnimations'][4]['frames'] for a in d}
b=(w/'lamp.djnt').read_bytes()
angles=[struct.unpack_from('12f',b,256+96*i)for i in range(71)]
assert abs(angles[18][2]-1)<.01
code='''// jugem_lamp.brres lamp_model CHR0 rotates 5 degrees per tick.
// The exported geometry already includes the root bind translation.
struct BeaconFrame {uint32_t red,beam,glow;};
constexpr BeaconFrame BeaconFrames[]={
'''
for i in range(72):
 code+='    {'+','.join(hex(clr[key][str(i)])+'u' for key in ['lamp_red','beam','glow'])+'},\n'
code+='''};
void bindBeacon(void* context,std::size_t sub){
    const auto& frame=*static_cast<const BeaconFrame*>(context);
    for(int i=0;i<6;++i)C3D_TexEnvInit(C3D_GetTexEnv(i));
    auto* e=C3D_GetTexEnv(0);
    auto* next=C3D_GetTexEnv(1);
    const auto pica=[](uint32_t c){return (c>>24)|((c>>8)&0xff00u)|((c<<8)&0xff0000u)|(c<<24);};
    if(sub==1){
        // Beam: lerp(C1,C0,TEX0) with A0*TEXA.
        C3D_TexEnvColor(e,0x000000c8u);
        C3D_TexEnvSrc(e,C3D_Both,GPU_CONSTANT);
        C3D_TexEnvFunc(e,C3D_Both,GPU_REPLACE);
        C3D_TexEnvColor(next,pica(frame.beam));
        C3D_TexEnvSrc(next,C3D_RGB,GPU_CONSTANT,GPU_PREVIOUS,GPU_TEXTURE0);
        C3D_TexEnvFunc(next,C3D_RGB,GPU_INTERPOLATE);
        C3D_TexEnvSrc(next,C3D_Alpha,GPU_TEXTURE0,GPU_CONSTANT);
        C3D_TexEnvFunc(next,C3D_Alpha,GPU_MODULATE);
    }else if(sub==2){
        C3D_TexEnvColor(e,pica(frame.glow)|0xff000000u);
        C3D_TexEnvSrc(e,C3D_Both,GPU_CONSTANT);
        C3D_TexEnvFunc(e,C3D_Both,GPU_REPLACE);
    }else if(sub==3){
        C3D_TexEnvColor(e,pica(frame.red));
        C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE0,GPU_CONSTANT);
        C3D_TexEnvFunc(e,C3D_RGB,GPU_ADD);
        C3D_TexEnvSrc(e,C3D_Alpha,GPU_CONSTANT);
        C3D_TexEnvFunc(e,C3D_Alpha,GPU_REPLACE);
    }else{
        C3D_TexEnvSrc(e,C3D_Both,GPU_TEXTURE0,GPU_PRIMARY_COLOR);
        C3D_TexEnvFunc(e,C3D_Both,GPU_MODULATE);
    }
}
void drawBeacon(Renderer& renderer,const Model& lamp,const C3D_Mtx& body,const float* head,unsigned elapsed){
    C3D_Mtx local,pose;
    store(local,head);Mtx_Multiply(&pose,&body,&local);
    const unsigned frame=elapsed%72;
    Mtx_Translate(&pose,PIVOT,true);
    Mtx_RotateY(&pose,frame*(Pi/36.f),true);
    Mtx_Translate(&pose,NEGATIVE,true);
    renderer.draw(lamp,pose,false,bindBeacon,BeaconFrames[frame]);
}
'''
pivot=angles[0][3::4]
for token,sign in [('PIVOT',1),('NEGATIVE',-1)]:code=code.replace(token,','.join('%.7ff'%(sign*x)for x in pivot))

(out/'judge_lamp_assets.hpp').write_text(data)
(out/'judge_lamp.inc').write_text(code)

def titles(root):
 texts=[]
 for line in (root/'src/menu_ui.cpp').read_text().splitlines():
  if 'c.chrome(' in line:texts+=re.findall(r'"([^"]+)"',line.split('c.chrome(')[1].split(',')[0].split(');')[0])
  if 'constexpr const char* GraphicsMenuTitles' in line:texts+=re.findall(r'"([^"]+)"',line)[1:]
 return list(dict.fromkeys(texts+['Start Race']))
g=font_strings(font,titles(root))
if g:
 header=['// BRFNT header runs, premultiplied Lanczos at Characters density.','struct HeaderInk {UiSpriteInfo sprite;const unsigned char* bytes;unsigned size;};']
 items=[]
 for i,label in enumerate(titles(root)):
  im=g[label];x,y=im.size
  # The Wii pane is 132.0256 units wide on a 608-unit canvas.
  # Its longest captions fit to width instead of keeping the full height.
  scale=min(1.,132.02563359*(400/608)/(x*30.6/51*(240/456)))
  tw=math.ceil(x*68/212*scale);th=math.ceil(17*scale)
  pw=1<<(tw-1).bit_length();ph=1<<(th-1).bit_length()
  if label=='Characters':continue
  p=w/str(i);png=p.with_suffix('.png');t3x=p.with_suffix('.t3x')
  canvas=Image.new('RGBA',(pw,ph));canvas.paste(im.convert('RGBa').resize((tw,th),Image.Resampling.LANCZOS).convert('RGBA'),(0,0));canvas.save(png)
  subprocess.run([str(tool('tex3ds')),'-f','rgba8','-z','lz11','-o',t3x,png],check=True)
  data=t3x.read_bytes();name=f'Heading{i}'
  header.append(f'alignas(4) constexpr unsigned char {name}[]={{')
  header.extend(' '+','.join(str(x) for x in data[j:j+20])+',' for j in range(0,len(data),20))
  header.append('};')
  items.append(' {{"header_%d","embedded/header/%d",%d.f,%d.f,%d.f/%d,%d.f/%d,"%s",0,0,%d},%s,sizeof %s},'%(i,i,x,y,tw,pw,th,ph,label,pw*ph*4,name,name))
 header+=['constexpr HeaderInk HeaderInks[]={',*items,'};']
 (out/'menu_header_ink.inc').write_text('\n'.join(header)+'\n')

from cook_rd_rules_text import footer_ink, save_texture
from cook_race_items import cook_image_sprite
labels = ['Optimized','Optimized (Route 1)']
images = font_strings(font, labels, full_ink=True)
ink = ''
for label, name in zip(labels, ['Optimized','OptimizedRoute']):
    im = images[label]
    size = (math.ceil(im.width*18/im.height),18)
    image = im.convert('RGBa').resize(size,Image.Resampling.LANCZOS).convert('RGBA')
    rec = cook_image_sprite(image,'ui_rd_variant_'+name,w)
    b = (w/rec['path']).read_bytes()
    ink+='alignas(4) static constexpr unsigned char '+name+'Ink[]={\n'+''.join(','.join(map(str,b[i:i+32]))+',\n' for i in range(0,len(b),32))+'};\n'
(out/'rd_optimized_ink.inc').write_text(ink)

rows=[];data=[]
for tag,name,style in [('Meltdown','Meltdown',0),('Question','?',33)]:
 raw=font_strings(font,[name],full_ink=bool(style))[name]
 img=footer_ink(raw) if style else raw.convert('RGBa').resize((round(raw.width*16/raw.height),16),Image.Resampling.LANCZOS).convert('RGBA')
 assert img.getbbox()
 img.save(w/(tag+'.png'))
 row,record=save_texture(img,('footer_caption_rd_' if style else 'rule_value_caption_')+name,name,style,img.size if style else raw.size,w)
 print(row)
 rows.append(row)
 blob=(w/record['path']).read_bytes()
 data.append('static constexpr unsigned char Meltdown'+tag+'Ink[]={'+','.join(map(str,blob))+'};')
(w/'rows.inc').write_text('\n'.join(rows)+'\n')
(out/'rd_meltdown_ink.inc').write_text('\n'.join(data)+'\n')

os.environ.update(MKW_FREEZE_NONLINEAR_UV='1', MKW_RACE_MATERIALS='1', MKW_FIRST_SAMPLER='1')
w = w/'rain'
for i, model in [(8,'thunder'),(10,'kinoko_p'),(11,'big_kinoko')]:
    mesh(args.assets/'common'/(model+'.brres'),model,'rain_'+str(i),w)
parts = sorted(w.glob('models/*.gmdl')) + sorted(w.glob('textures/*.t3x'))
if len(parts) != 11:
    raise ValueError('Expected three rain item models and eight textures')
lines=['// Generated from assets/common thunder, kinoko_p and big_kinoko BRRES.','#pragma once','namespace mkw::pack {','static bool rainAsset(const char* path,std::vector<uint8_t>& out){']
for p in parts:
 b=p.read_bytes()
 lines.append(' if(!std::strcmp(path,"'+p.relative_to(w).as_posix()+'")){\n  static constexpr uint8_t bytes[]={')
 for j in range(0,len(b),32):lines.append('   '+','.join(map(str,b[j:j+32]))+',')
 lines.append('  };out.assign(bytes,bytes+sizeof(bytes));return true;\n }')
lines+=[' return false;','}','}']
(out/'rd_rain_assets.hpp').write_text('\n'.join(lines)+'\n')

# Add the two embedded captions to the menu atlas lookup, once.
menu = out/'menu_assets.hpp'
if menu.exists():
    text = menu.read_text()
    marker = '#include <mkw/rd_free_roam_caption.inc>'
    if marker not in text:
        marker = 'inline constexpr UiSpriteInfo UiSprites[]={'
    for row in reversed(['{"variant_caption_Optimized","textures/ui_rd_variant_Optimized.t3x",189.f,51.f,0.523437500f,0.562500000f,"Optimized",0,0,16384},', '{"variant_caption_Optimized (Route 1)","textures/ui_rd_variant_OptimizedRoute.t3x",380.f,51.f,0.527343750f,0.562500000f,"Optimized (Route 1)",0,0,32768},']):
        if row.split(',')[0] not in text:
            if marker not in text:
                raise ValueError('Could not locate the UiSprites table')
            text = text.replace(marker, marker+'\n'+row,1)
    menu.write_text(text)
tmp.cleanup()
