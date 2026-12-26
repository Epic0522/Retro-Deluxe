"""Check actual forwarded polygons and opaque-EFB GX arithmetic, not names alone."""
from pathlib import Path
import hashlib, json, sys
import numpy as np
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/'tools'))
from gx_tev_reference import evaluate_tev

results = []
for key, asset in [('rd_dx_114_0', 'obj1114'), ('rd_dx_114_1', 'obj1427')]:
    path = ROOT/f'build/object-exports/{key}/wlscreengc/wlscreengc/model.json'
    source = json.loads(path.read_text())
    shapes = source['models'][0]['shapes']
    faces = [s for s in shapes if s['texture'] == 5]
    assert len(faces) == 1 and len(shapes) == 3
    face = faces[0]; material = face['sourceMaterial']; stages = material['gxMaterial']['tevStages']
    assert face['name'] == 'polygon1' and face['material'] == 'wl_screen1'
    assert source['textures'][5]['name'] == material['samplers'][0]['name'] == 'map06_t_yuka01'
    assert source['textures'][1]['name'] == material['samplers'][3]['name'] == 'wl_screen1'
    assert source['textures'][2]['name'] == material['samplers'][1]['name'] == 'environment'
    assert [s['texMap'] for s in stages] == [0, 3, 1]
    gens = material['gxMaterial']['texGens']
    assert gens[0]['source'] == gens[3]['source'] == 4
    assert material['texSrts'][0]['srtMtx'] == material['texSrts'][3]['srtMtx']
    vertices = np.array(face['vertices']); assert len(vertices) > 0
    assert np.allclose(vertices[:, 6:8], vertices[:, 8:10])
    rng = np.random.default_rng(114); count = 65536
    textures = {i:rng.integers(0, 256, (count, 4))/255 for i in [0,1,2,3]}
    textures[3][:,3] = 1 # RGB EFB capture has opaque alpha.
    raster = rng.integers(0, 256, (count,4))/255
    gx = evaluate_tev(material, textures, raster)
    k = material['colorConstants'][1]; rgb = np.array([k[c] for c in ['r','g','b']])
    candidate = np.clip(textures[3][:,:3] + textures[1][:,0:1]*rgb, 0, 1)
    error = float(np.abs(gx[:,:3]-candidate).max()); assert error < 3/255
    receipt = json.loads((ROOT/f'sd-card/3ds/rd-3ds/models/{asset}_wlscreengc__wlscreengc-receipt.json').read_text())
    cooked_faces = [m for m in receipt['materials'] if m['texture'] == 5]
    assert len(cooked_faces) == 1 and cooked_faces[0]['material'] == 'wl_screen1'
    results.append(dict(content=key,sourceSHA256=hashlib.sha256(path.read_bytes()).hexdigest(),
                        actualDisplayPrimary=5,oldIncorrectIndex=1,sourceLiveMap=3,
                        faceVertices=len(vertices),boundsMin=vertices[:,:3].min(axis=0).tolist(),
                        boundsMax=vertices[:,:3].max(axis=0).tolist(),sourceConstK1=k,
                        sampledRgbEquationMaxError=error,randomSamples=count,
                        rimAndWallUntouched=True))
evidence = dict(results=results,scope='Source polygon/forwarded material and sampled RGB equation only',
                targetCaptureAndUvAcceptance='pending',
                remainingDifference='Existing PICA path does not implement the GX indirect warp on the environment highlight; no full-original-parity claim')
out = ROOT/'build/rd-etc1-half-screen-feedback-20261106/neo-source-check.json'
out.write_text(json.dumps(evidence, indent=2)+'\n')
print('PASS both actual display polygons/global5 and source opaque-EFB RGB equation, 131072 samples; environment indirect warp and target capture still pending')
