import fs from 'node:fs';
import {execFileSync} from 'node:child_process';
import {pathToFileURL} from 'node:url';
import path from 'node:path';
execFileSync('node',['tools/bundle_cooker.mjs','tools/rd_animated_tev.ts']);
const {compileAnimatedTev}=await import(pathToFileURL(path.resolve('build/rd_animated_tev.mjs')));
const document=JSON.parse(fs.readFileSync('build/object-exports/rd_dx_53_1/pukupuku/pukupuku/model.json'));
const material=document.models.flatMap(m=>m.shapes).find(s=>s.material==='mat_teresa_body').sourceMaterial;
const clips=JSON.parse(fs.readFileSync('build/dx-feedback-11/pukupuku-clr-source.json'));
for(const clip of clips)for(const mat of clip.matAnimations)for(const track of mat.clrAnimations)if(track)track.frames=Uint32Array.from(Object.values(track.frames));
const original=compileAnimatedTev(material,clips);
if(!original.program||original.colorTrack)throw Error('Unused C1 must leave the source formula unchanged');
// Exercise a consumed animated register using the real clip's byte keys.
// This C1-to-C0 reassignment is a synthetic regression, not an authored edit.
const synthetic=structuredClone(clips);
const tracks=synthetic[0].matAnimations[0].clrAnimations;
tracks[4]=tracks[5];tracks[5]=null;
const compiled=compileAnimatedTev(material,synthetic);
if(!compiled.colorTrack||compiled.colorTrack.samples.length!==60)throw Error('Missing dynamic C0 colour track');
if(new Set(compiled.colorTrack.samples).size<2)throw Error('Animated endpoint collapsed to a constant');
if(compileAnimatedTev(material,[...clips,...clips]).program)throw Error('Multiple clips require selection');
fs.writeFileSync(process.argv[2],JSON.stringify({material,compiled,authoredFrames:Array.from(tracks[4].frames)}));
