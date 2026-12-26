import fs from 'node:fs';
import path from 'node:path';
import {createHash} from 'node:crypto';
import ArrayBufferSlice from '../vendor/noclip/src/ArrayBufferSlice.js';
import {parse} from '../vendor/noclip/src/rres/brres.js';

const [source, existingExport, output, publicSource] = process.argv.slice(2);
if (!source || !existingExport || !output) {
    throw new Error('Specify source course_model.brres, existing model.json and output directory');
}
function read(file: string) {
    const bytes = fs.readFileSync(file);
    return {sha256: createHash('sha256').update(bytes).digest('hex'),
        archive: parse(new ArrayBufferSlice(bytes.buffer, bytes.byteOffset, bytes.byteLength))};
}
const original = read(source);
const {archive} = original;
const content = 'rd_dx_130_1';
const displays = [
    {name: 'ads', clipName: 'course0', period: 200},
    {name: 'mktv_road', clipName: 'course0', period: 200},
    {name: 'drome_rave', clipName: 'course3', period: 50},
    {name: 'countdown', clipName: 'course3', period: 50},
];
const duration = 200;
function patterns(brres: typeof archive) {
    return displays.map(({name, clipName, period}) => {
        const clips = brres.pat0.filter(clip => clip.name === clipName);
        if (clips.length !== 1 || clips[0].duration !== period || clips[0].loopMode !== 1 || duration % period)
            throw new Error('Electrodrome source screen clip changed: ' + clipName);
        const clip = clips[0];
        const track = clip.matAnimations.find(track => track.materialName === name);
        const texture = track?.texAnimations[0];
        if (!texture || !texture.texIndexValid || texture.palIndexValid || track!.texAnimations.filter(Boolean).length !== 1)
            throw new Error('Unexpected Electrodrome screen texture binding: ' + name);
        const keys = texture.animationTrack;
        if (!keys.length || keys[0].frame !== 0 || keys.some((key, i) =>
            !Number.isFinite(key.frame) || (i > 0 && key.frame < keys[i - 1].frame) || !clip.texNames[key.texIndex]))
            throw new Error('Invalid Electrodrome PAT0 keys: ' + name);
        let index = 0;
        const loop = Array.from({length: period + 1}, (_, tick) => {
            while (index + 1 < keys.length && keys[index + 1].frame <= tick) ++index;
            return clip.texNames[keys[index].texIndex];
        });
        const samples = Array.from({length: duration + 1}, (_, tick) => loop[tick ? (tick - 1) % period + 1 : 0]);
        return {name, clipName, period, samples, keys: keys.length};
    });
}
const tracks = patterns(archive);
const external = publicSource ? read(publicSource) : undefined;
if (external && JSON.stringify(tracks) !== JSON.stringify(patterns(external.archive)))
    throw new Error('Public source has a different playable PAT0 sequence');
const cooked = JSON.parse(fs.readFileSync(existingExport, 'utf8'));
const textures: {name: string, runtimeName?: string}[] = cooked.textures;
if (textures.length !== archive.tex0.length || !textures.every((entry, i) => entry.name === archive.tex0[i].name))
    throw new Error('Electrodrome BRRES and cooked source use different texture tables');
const indices = new Map(textures.map(({name}, i) => [name, i]));
if (indices.size !== textures.length) throw new Error('Duplicate Electrodrome texture name');
let nameHash = 2166136261;
textures.forEach((entry, i) => {
    const runtimeName = entry.runtimeName ?? content + '_' + String(i).padStart(3, '0');
    if (Buffer.byteLength(runtimeName) > 63) throw new Error('Invalid cooked texture name');
    const encoded = Buffer.alloc(64);
    encoded.write(runtimeName);
    for (const byte of encoded) nameHash = Math.imul(nameHash ^ byte, 16777619) >>> 0;
});
const shapes = cooked.models.flatMap((model: {shapes: any[]}) => model.shapes);
const payload = Buffer.alloc(16 + tracks.length * (4 + 2 * (duration + 1)));
payload.write('TPA1'); payload.writeUInt32LE(nameHash, 4); payload.writeUInt32LE(textures.length, 8);
payload.writeUInt16LE(tracks.length, 12); payload.writeUInt16LE(duration, 14);
let offset = 16;
const bindings = tracks.map(track => {
    const shape = shapes.filter((shape: any) => shape.material === track.name);
    if (shape.length !== 1 || shape[0].primaryMap !== 0 || shape[0].secondary !== -1 ||
        shapes.filter((other: any) => other.texture === shape[0].texture).length !== 1)
        throw new Error('Electrodrome cooked screen material changed: ' + track.name);
    const index = shape[0].texture;
    payload.writeUInt16LE(index, offset);
    offset += 4;
    for (const name of track.samples) {
        const frame = indices.get(name);
        if (frame === undefined) throw new Error('Missing Electrodrome source animation texture: ' + name);
        payload.writeUInt16LE(frame, offset);
        offset += 2;
    }
    return {material: track.name, clip: track.clipName, period: track.period,
        staticTexture: textures[index].name, index, sourceKeys: track.keys,
        frameNames: track.samples, uniqueTextures: new Set(track.samples).size};
});
const relative = 'models/rd_dx_130_1_000.pat';
fs.mkdirSync(path.join(output, path.dirname(relative)), {recursive: true});
fs.writeFileSync(path.join(output, relative), payload);
fs.writeFileSync(path.join(output, 'pattern-receipt.json'), JSON.stringify({
    source: {path: source, sha256: original.sha256}, publicSource: external && {path: publicSource, sha256: external.sha256},
    duration, textureNamesHash: nameHash, textureCount: textures.length, bindings, relative, bytes: payload.length,
    sha256: createHash('sha256').update(payload).digest('hex'),
}, null, 2) + '\n');
