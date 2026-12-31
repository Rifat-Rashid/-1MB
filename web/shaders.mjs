// Packs the shaders in shaders/ into src/shaders.h:  node shaders.mjs
// Comments and spare blanks go. Many shaders have lines in common, so each different line is kept once, and a
// shader is a list of line numbers. order.txt says in which order the program knows them.
import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';

const root = path.dirname(fileURLToPath(import.meta.url));
const read = f => fs.readFileSync(path.join(root, 'shaders', f), 'utf8').replace(/\r/g, '');
const whole = s => s.replace(/^#include "(.+)"$/gm, (_, f) => whole(read(f)));

/** Without what only people need. A new line begins after each statement that declares something. */
function slim(text) {
  const out = [];
  for (let l of text.replace(/\/\*[\s\S]*?\*\//g, '').split('\n')) {
    l = l.replace(/\/\/.*$/, '').trim().replace(/\s+/g, ' ');
    if (!l) continue;
    if (l[0] === '#') {
      out.push(l);
      continue;
    }
    l = l.replace(/ ?([-+*\/=<>!&|?:,;(){}\[\]]) ?/g, '$1');
    const words =
        'vec|float|void|mat|uniform|in|out|flat|layout|struct|int|bool|const|ivec|uvec|precision|highp';
    out.push(...l.replace(new RegExp(`([;}])(?=(?:${words})\\b)`, 'g'), '$1\n').split('\n'));
  }
  return out;
}

export function pack() {
  const names = read('order.txt').trim().split('\n'), lines = new Map(), uniforms = new Set(), lists = [];
  let raw = 0;
  for (const n of names)
    for (const part of whole(read(n + '.glsl')).split(/^\/\/! \w+$/m).slice(1)) {
      raw += part.length;
      for (const m of part.matchAll(/uniform\s+(?:highp\s+|lowp\s+|mediump\s+)?\w+\s+([^;]+);/g))
        for (const u of m[1].split(',')) uniforms.add(u.trim().replace(/\[.*/, ''));
      lists.push(slim(part).map(l => {
        if (!lines.has(l)) lines.set(l, lines.size);
        return lines.get(l);
      }));
    }
  const text = [...lines.keys()].join('\n'), u = [...uniforms].sort();
  const file = `// Made by shaders.mjs from the files in shaders/. Do not edit.
#pragma once
#include <cstdint>
enum Uniform : uint8_t { ${u.join(', ')}, UNIFORMS };
static const char* const UNIFORM_NAMES[] = { ${u.map(s => `"${s}"`).join(', ')} };
enum ShaderName : uint8_t { ${names.map(k => 'S_' + k).join(', ')}, SHADER_TEXTS };
static const char SHADER_LINES[] = ${text.match(/[\s\S]{1,12000}/g).map(p => JSON.stringify(p)).join('\n')};
// for each shader, corners first: how many lines, and which
static const uint16_t SHADER_PARTS[] = { ${lists.map(l => [l.length, ...l].join(',')).join(',\n')} };
`;
  const to = path.join(root, 'src/shaders.h');
  if (!fs.existsSync(to) || fs.readFileSync(to, 'utf8') !== file) fs.writeFileSync(to, file);
  return `${names.length} shaders, ${raw} characters, ${text.length} after packing`;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) console.log(pack());
