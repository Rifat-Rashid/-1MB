// Puts page.html, style.css and js/ into one page that needs nothing beside it: node build.mjs
// index.html is what you play and what you put online. Change the parts, not index.html.
import fs from 'node:fs';
import path from 'node:path';
import {gzipSync} from 'node:zlib';
import {fileURLToPath} from 'node:url';
const root = path.dirname(fileURLToPath(import.meta.url)),
      read = f => fs.readFileSync(path.join(root, f), 'utf8'), LIMIT = 2e6;

export function build() {
  let n = 0;
  const html = read('page.html')
                   .replace(/<link rel="stylesheet" href="([^"]+)">/, (_, f) => `<style>\n${read(f)}</style>`)
                   .replace(/<script src="([^"]+)"><\/script>/g, (_, f) => {
                     n++;
                     const js = read(f);
                     if (/<\/script|<!--/i.test(js)) throw Error(`${f} would end its own script tag`);
                     js.split('\n').forEach((l, i) => {
                       if (/\S.*\s\/\/ [^`]*(\) ?;|; ?\}|\} ?\}) *$/.test(l))
                         throw Error(`${f}:${i + 1} has code behind a comment, which switches it off`);
                     });
                     return `<script>\n${js}</script>`;
                   });
  if (!n || /<script src|rel="stylesheet"/.test(html)) throw Error('a part of the page was not taken in');
  if (Buffer.byteLength(html) > LIMIT) throw Error(`the page is over ${LIMIT / 1e6} MB`);
  if (!fs.existsSync(path.join(root, 'index.html')) || read('index.html') !== html)
    fs.writeFileSync(path.join(root, 'index.html'), html);
  return html;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const h = build();
  console.log(`index.html: ${(Buffer.byteLength(h) / 1e6).toFixed(2)} MB, ${
      (gzipSync(h).length / 1e6).toFixed(2)} MB as sent over the web`);
}
