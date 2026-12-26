import * as esbuild from 'esbuild';
import fs from 'node:fs';
import path from 'node:path';
// Keep upstream files intact. CHR0 storage flags (22..24) select the packed
// data, independently of playback PATCH flags (7..9), as ResAnmChr::getAnmResult
// does. SRT0 SCALE_ONE omits both scale values. Do not advance into rotation.
// Offline cooker never instantiates browser
// renderers/animation players. Retain the real material optimizer as a slice.
// Path filters accept / and \ separators: esbuild reports native paths on Windows.
const entry=process.argv[2];
if (!entry || !/^tools\/[^/]+\.ts$/.test(entry) || !fs.existsSync(entry)) throw new Error('Specify exactly one existing tools/<name>.ts exporter');
await esbuild.build({entryPoints:[entry],bundle:true,platform:'node',format:'esm',outdir:process.env.MKW_EXPORTER_OUTPUT || 'build',outExtension:{'.js':'.mjs'},plugins:[{name:'offline-parser',setup(b){
 b.onLoad({filter:/[\\/]rres[\\/]brres\.ts$/},a=>({contents:fs.readFileSync(a.path,'utf8').replace("import { GXTextureMapping }", "import type { GXTextureMapping }")
 .replace('if (!(flags & Flags.SCALE_NOT_EXIST))\n        scaleX = nextAnimationTrack(scaleFormat, !!(flags & Flags.SCALE_X_CONSTANT));\n\n    if (!(flags & Flags.SCALE_UNIFORM)) {',
          'if (flags & Flags.REQUIRE_SCALE) {\n        scaleX = nextAnimationTrack(scaleFormat, !!(flags & Flags.SCALE_X_CONSTANT));\n    if (!(flags & Flags.SCALE_UNIFORM)) {')
 .replace('    let rotationX = null, rotationY = null, rotationZ = null;', '    }\n    let rotationX = null, rotationY = null, rotationZ = null;')
 .replace('if (!(flags & Flags.ROTATE_NOT_EXIST)) {','if (flags & Flags.REQUIRE_ROTATE) {')
 .replace('if (!(flags & Flags.TRANS_NOT_EXIST)) {','if (flags & Flags.REQUIRE_TRANS) {')
 .replace('if (!(flags & Flags.SCALE_ONE))\n        scaleS = nextAnimationTrack(!!(flags & Flags.SCALE_S_CONSTANT));\n\n    if (!(flags & Flags.SCALE_UNIFORM))',
          'if (!(flags & Flags.SCALE_ONE)) {\n        scaleS = nextAnimationTrack(!!(flags & Flags.SCALE_S_CONSTANT));\n    if (!(flags & Flags.SCALE_UNIFORM))')
 .replace('    if (!(flags & Flags.ROT_ZERO))\n        rotation = nextAnimationTrack', '    }\n    if (!(flags & Flags.ROT_ZERO))\n        rotation = nextAnimationTrack')
 .replace('const plt0_ = assertExists(plt0.find((entry) => entry.name === tex0_.name));',
          `const palette = plt0.find((entry) => entry.name === tex0_.name);
                if (!palette && (tex0_.name === 'lm_0' || tex0_.name === 'lm_1')) {
                    // The course lighting pass supplies these textures.
                    tex0.pop();
                    continue;
                }
                const plt0_ = assertExists(palette, tex0_.name);`),loader:'ts',resolveDir:path.dirname(a.path)}));
 b.onResolve({filter:/gx_render\.js$/},a=>({path:path.resolve(a.resolveDir,a.path.replace(/\.js$/,'.ts')),namespace:'optimizer'}));
 b.onLoad({filter:/.*/,namespace:'optimizer'},a=>{const s=fs.readFileSync(a.path,'utf8');return {contents:"import * as GX from './gx_enum.js';\nimport type * as GX_Material from './gx_material.js';\n"+s.slice(s.indexOf('function autoOptimizeMaterialHasPostTexMtxBlock'),s.indexOf('\n}',s.indexOf('export function autoOptimizeMaterial('))+2),loader:'ts',resolveDir:path.dirname(a.path)};});
 b.onResolve({filter:/rustlib\.js$/},()=>({path:'unused-browser-rust',namespace:'shim'}));
 b.onLoad({filter:/.*/,namespace:'shim'},()=>({contents:'export const rust = new Proxy({}, {get(){throw new Error("Unexpected browser-only Rust dependency in offline BRRES parsing");}});'}));
}}]});
