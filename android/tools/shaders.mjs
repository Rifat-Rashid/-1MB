// Takes the shaders of the web version over as they are: app/src/main/cpp/shaders.h.   node tools/shaders.mjs
// <folder of the web version> Comments and spare blanks go. Many shaders have lines in common, so each
// different line is kept once, and a shader is a list of lines.
import fs from 'node:fs';
import path from 'node:path';
import vm from 'node:vm';
import {fileURLToPath} from 'node:url';
const web = process.argv[2],
      out = path.join(path.dirname(fileURLToPath(import.meta.url)), '../app/src/main/cpp/shaders.h'),
      ctx = vm.createContext({console, Math, structuredClone});
const src = ['core', 'world', 'weather', 'tyre', 'leaves', 'truck', 'gfx', 'models', 'shaders', 'scans']
                .map(f => fs.readFileSync(path.join(web, 'js', f + '.js'), 'utf8'))
                .join('\n');
const all = {
  ...vm.runInContext(src + '\nSHADERS', ctx),
  ...Object.fromEntries(Object.entries(vm.runInContext('BAKES', ctx)).map(([k, v]) => ['bake_' + k, v]))
};
const slim = s =>
    s.replace(/\/\*[\s\S]*?\*\//g, '')
        .split('\n')
        .map(l => l.replace(/\/\/.*$/, '').trim())
        .filter(Boolean)
        .flatMap(
            l => (
                l[0] === '#' ?
                    [l.replace(/\s+/g, ' ')] :
                    l.replace(/\s+/g, ' ')
                        .replace(/ ?([-+*\/=<>!&|?:,;(){}\[\]]) ?/g, '$1')
                        .replace(
                            /([;}])(?=(?:vec|float|void|mat|uniform|in|out|flat|layout|struct|int|bool|const|ivec|uvec|precision|highp)\b)/g,
                            '$1\n')
                        .split('\n')));
const lines = new Map(), lists = {}, names = new Set(), add = l => {
  if (!lines.has(l)) lines.set(l, lines.size);
  return lines.get(l);
};
let raw = 0;
for (const [k, vf] of Object.entries(all))
  lists[k] = vf.map(s => {
    raw += s.length;
    for (const m of s.matchAll(/uniform\s+(?:highp\s+|lowp\s+|mediump\s+)?\w+\s+([^;]+);/g))
      for (const n of m[1].split(',')) names.add(n.trim().replace(/\[.*/, ''));
    return slim(s).map(add);
  });
const text = [...lines.keys()].join('\n'), parts = text.match(/[\s\S]{1,12000}/g), n = [...names].sort(),
      ks = Object.keys(lists);
fs.writeFileSync(
    out,
    `// Made by tools/shaders.mjs from the web version. Do not edit.
#pragma once
#include <cstdint>
enum Uniform : uint8_t { ${n.join(', ')}, UNIFORMS };
static const char* const UNIFORM_NAMES[] = { ${n.map(s => `"${s}"`).join(', ')} };
enum ShaderName : uint8_t { ${ks.map(k => 'S_' + k).join(', ')}, SHADER_TEXTS };
static const char SHADER_LINES[] = ${parts.map(p => JSON.stringify(p)).join('\n')};
static const uint16_t SHADER_PARTS[] = { ${
        ks.flatMap(k => lists[k].map(l => [l.length, ...l].join(',')))
            .join(',\n')} }; // for each shader, corners first: how many lines, and which
`);
console.log(
    ks.length, 'shaders', raw, 'characters,', text.length, 'after', lines.size, 'lines;', n.length,
    'uniforms');
