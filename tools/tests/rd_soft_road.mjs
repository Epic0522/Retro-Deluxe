// Export the candidate program independently of the course cooker.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import {pathToFileURL} from 'node:url';
import esbuild from 'esbuild';
const directory = path.resolve('build/dx-feedback-11');
fs.mkdirSync(directory, {recursive: true});
const bundle = path.join(directory, 'rd-soft-road.mjs');
await esbuild.build({entryPoints: ['tools/rd_soft_road.ts'], bundle: true,
    platform: 'node', format: 'esm', outfile: bundle});
const {compileSoftRoad} = await import(pathToFileURL(bundle));
const rows = [];
for (const key of ['rd_dx_103_1', 'rd_dx_103_2']) {
    const source = `build/object-exports/${key}/aurora/aurora/model.json`;
    const data = JSON.parse(fs.readFileSync(source));
    const shape = data.models.flatMap(model => model.shapes).find(shape => shape.material === 'aurora');
    const result = compileSoftRoad(shape.sourceMaterial);
    assert(result, key);
    assert.equal(result.primaryMap, 1);
    assert.equal(result.secondaryMap, 0);
    const surfaceOnly = compileSoftRoad(shape.sourceMaterial, true);
    assert.equal(surfaceOnly.primaryMap, 0);
    assert.equal(surfaceOnly.primaryCoord, 0);
    assert.equal(surfaceOnly.secondaryMap, -1);
    assert.equal(surfaceOnly.reflectionRemoved, true);
    assert.equal(surfaceOnly.tevProgram.stages.length, 1);
    const projected = structuredClone(shape.sourceMaterial);
    projected.gxMaterial.texGens[1].source = 0;
    projected.gxMaterial.texGens[1].type = 0;
    projected.texSrts[1].mapMode = 2;
    assert.equal(compileSoftRoad(projected), null);
    assert.equal(compileSoftRoad(projected, true).primaryMap, 0);
    projected.gxMaterial.tevStages[0].indTexMatrix = 0;
    assert.equal(compileSoftRoad(projected, true), null);
    const lit = structuredClone(shape.sourceMaterial);
    lit.gxMaterial.lightChannels[0].colorChannel.lightingEnabled = true;
    assert.equal(compileSoftRoad(lit), null);
    rows.push({key, source, sourceMaterial: shape.sourceMaterial, result});
}
fs.writeFileSync(path.join(directory, 'soft-road-candidates.json'), JSON.stringify(rows));
