"""Retain every authored Shipyard water top, including its deep ship interior."""
from pathlib import Path
import hashlib,json,struct
from cook_water_surfaces import kmp
from cook_tunnel_water import tunnel_triangles

ROOT=Path(__file__).resolve().parents[1]
CONTENT='rd_dx_113_1'
PINS={
    'model':'790ccce9f2718f4c17f6863b5749993231570784a0b5ef987f00253a08f4bbd1',
    'kmp':'d54efbfce52202a4dde8533a3866b1fced747835f418034ca06185a6b760e140',
    'kcl':'5d28dcb639db09430f5dca91b14079849eb7fa2241aab3c1a6a9de93bd21d42d',
    'receipt':'562891669def8eba7309a20b0fca6662051e54c9d48daf0276a613a3d1916b6b',
}

def cook(output):
    base=ROOT/'build/rd-courses'/CONTENT
    source=ROOT/'assets/courses'/CONTENT
    files={'model':base/'course/model.json','kmp':source/'course.kmp',
           'kcl':source/'course.kcl','receipt':base/'receipt.json'}
    sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
    for name,path in files.items():
        if sha(path)!=PINS[name]:raise ValueError('Shipyard source changed: '+name)
    data=json.loads(files['model'].read_text())
    points,segments=kmp(files['kmp'])
    triangles=[]
    accepted=[]
    for model in data['models']:
        for shape in model['shapes']:
            if shape['material'] not in ('mr_water','mr_water_alpha'):continue
            texture=data['textures'][shape['texture']]['name']
            if texture!='mt_water' or texture not in [s.get('name') for s in shape['sourceMaterial']['samplers']]:
                raise ValueError('Shipyard source water binding changed')
            vertices=shape['vertices']
            before=len(triangles)
            for i in range(0,len(vertices),3):
                tri=vertices[i:i+3]
                if len(tri)!=3 or min(v[4] for v in tri)<.8 or any(abs(v[1]-18999.9609375)>1 for v in tri):
                    raise ValueError('Shipyard source water top changed')
                a,b,c=[v[:3] for v in tri]
                if abs((b[2]-c[2])*(a[0]-c[0])+(c[0]-b[0])*(a[2]-c[2]))>=1:
                    triangles.append([*a,*b,*c])
            accepted.append(dict(material=shape['material'],triangles=len(triangles)-before))
    if len(triangles)!=115 or len(segments)!=206:raise ValueError('Shipyard source water/route counts changed')
    # The generic producer discarded faces when every nearby ENPT was more
    # than 4100 below them. Shipyard's deepest original ENPT is 7114 below.
    # Keep the source footprint and the existing runtime route/layer guard.
    tunnel=tunnel_triangles(CONTENT,files['kmp'])
    triangles.extend(tunnel)
    accepted.append(dict(material='WaterDive tunnel',triangles=len(tunnel)))
    payload=struct.pack('<4sII',b'WTR1',len(triangles),len(segments))
    payload+=b''.join(struct.pack('<9f',*t) for t in triangles)
    payload+=b''.join(struct.pack('<6f',*a,*b) for a,b in segments)
    path=Path(output)/'models'/f'{CONTENT}_water.bin'
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_bytes(payload)
    return dict(content=CONTENT,path=str(path),triangles=len(triangles),segments=len(segments),
                accepted=accepted,maxDepth=8000,deepestENPT=18999.9609375-min(p[1] for p in points),
                sha256=sha(path),sourcePins=PINS,courseRecipeSHA256=sha(Path(__file__)))
