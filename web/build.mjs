// Makes index.html, the whole game in one page:  node build.mjs [quick]
// It needs Emscripten. Give the folder of emsdk in EMSDK, or have em++ on the path. quick: less small, for
// trying things out. index.html is what you play and what you put online. Change the parts, not index.html.
import {spawn} from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {deflateRawSync, gzipSync} from 'node:zlib';
import {pack} from './shaders.mjs';

const root = path.dirname(fileURLToPath(import.meta.url)), LIMIT = 2e6, quick = process.argv[2] === 'quick';
const at = (...p) => path.join(root, ...p), out = at('build', quick ? 'quick' : 'small');
const sdk = process.env.EMSDK, em = sdk ? path.join(sdk, 'upstream/emscripten/em++') : 'em++';
const size = b => (b.length / 1000).toFixed(0) + ' KB';

const run = args => new Promise((ok, no) => {
  const p = spawn(em + (process.platform === 'win32' ? '.exe' : ''), args, {stdio: 'inherit', cwd: root});
  p.on('error', no);
  p.on('close', code => code ? no(Error('the compiler has found a mistake')) : ok());
});

const COMPILE = [
  '-std=c++20', '-Wall', '-fno-exceptions', '-fno-rtti', '-ffp-contract=off', '-msimd128',
  ...(quick ? [] : ['-flto'])
];
// what runs many times a picture is made fast, all the rest small
const FAST = ['truck.cpp', 'world.cpp', 'trail.cpp', 'sound.cpp', 'core.cpp'];
const LINK = [
  quick ? '-O1' : '-O2',
  ...(quick ? [] : ['-flto']),
  '-msimd128',
  '-fno-exceptions',
  '-fno-rtti',
  '--js-library=src/browser.js',
  '-sMIN_WEBGL_VERSION=2',
  '-sMAX_WEBGL_VERSION=2',
  '-sGL_ENABLE_GET_PROC_ADDRESS=0',
  '-sINITIAL_MEMORY=64MB',
  '-sALLOW_MEMORY_GROWTH',
  '-sENVIRONMENT=web',
  '-sFILESYSTEM=0',
  '-sMALLOC=emmalloc',
  '-sSTACK_SIZE=1MB',
  '-sTEXTDECODER=2',
  '-sDEFAULT_LIBRARY_FUNCS_TO_INCLUDE=$Page',
  '-sINCOMING_MODULE_JS_API=instantiateWasm,onRuntimeInitialized',
  '-sEXPORTED_FUNCTIONS=___wasm_call_ctors',
  '--no-entry',
  '--pre-js=src/open.js'
];

console.log(pack());
fs.mkdirSync(out, {recursive: true});
const newest = f => fs.existsSync(f) ? fs.statSync(f).mtimeMs : 0, all = fs.readdirSync(at('src'));
const heads =
    Math.max(newest(at('build.mjs')), ...all.filter(f => f.endsWith('.h')).map(f => newest(at('src', f))));
const todo = all.filter(f => f.endsWith('.cpp')),
      objects = todo.map(f => path.join('build', path.basename(out), f + '.o'));
const old = todo.filter((f, i) => newest(at(objects[i])) < Math.max(heads, newest(at('src', f))));
const next = async () => {
  for (let f; (f = old.pop());)
    await run([
      ...COMPILE,
      quick                ? '-O1' :
          FAST.includes(f) ? '-O3' :
                             '-Os',
      '-c', 'src/' + f, '-o', path.join('build', path.basename(out), f + '.o')
    ]);
};
await Promise.all(Array.from({length: Math.max(1, Math.min(8, os.cpus().length - 2))}, next));
await run([...LINK, ...objects, '-o', path.join('build', path.basename(out), 'game.js')]);

const wasm = fs.readFileSync(path.join(out, 'game.wasm')), js = fs.readFileSync(path.join(out, 'game.js'));
const zip = b => JSON.stringify(deflateRawSync(b, {level: 9, memLevel: 9}).toString('base64'));
const page = fs.readFileSync(at('page.html'), 'utf8')
                 .replace(/\r/g, '')
                 .replace('PROGRAM', () => '\n' + zip(wasm))
                 .replace('SCRIPT', () => '\n' + zip(js));
if (page.length > LIMIT) throw Error(`the page is over ${LIMIT / 1e6} MB`);
fs.writeFileSync(quick ? path.join(out, 'index.html') : at('index.html'), page);
console.log(`program ${size(wasm)}, script ${size(js)}; index.html ${page.length} bytes, ${
    gzipSync(page).length} as sent over the web`);
