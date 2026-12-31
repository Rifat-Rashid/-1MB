// A small local server for playing and testing: node serve.mjs, then http://localhost:5173
// node serve.mjs --phone also lets phones on the same Wi-Fi open it. They get the finished game page and
// nothing else in this folder.
import http from 'node:http';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {build} from './build.mjs';
const root = path.dirname(fileURLToPath(import.meta.url)), port = +process.env.PORT || 5173,
      phone = process.argv.includes('--phone'), types = {
        '.html': 'text/html; charset=utf-8',
        '.js': 'text/javascript; charset=utf-8',
        '.css': 'text/css; charset=utf-8'
      };
const plain = a => (a || '').replace(/^::ffff:/, ''), here = a => a === '::1' || /^127\./.test(a),
      home = a => /^(10\.|192\.168\.|172\.(1[6-9]|2\d|3[01])\.)/.test(a);
http.createServer((q, r) => {
      const no = (code, text) => {
        r.writeHead(code);
        r.end(text);
      }, from = plain(q.socket.remoteAddress);
      let p;
      try {
        p = path.normalize(decodeURIComponent(q.url.split('?')[0]));
      } catch {
        return no(400, 'bad address');
      }
      if (p.endsWith(path.sep)) p += 'index.html';
      if (!here(from) && !(home(from) && p === path.sep + 'index.html')) return no(404, 'not found');
      if (path.basename(p) === 'index.html') try {
          build();
        } catch (e) {
          console.error(e.message);
        }
      const f = path.join(root, p);
      if (!f.startsWith(root + path.sep) || !types[path.extname(f)] || !fs.existsSync(f))
        return no(404, 'not found');
      r.writeHead(200, {'content-type': types[path.extname(f)], 'cache-control': 'no-store'});
      fs.createReadStream(f).pipe(r);
    })
    .listen(port, phone ? '0.0.0.0' : '127.0.0.1', () => {
      console.log(`On this computer: http://localhost:${port}`);
      if (phone)
        for (const [n, l] of Object.entries(os.networkInterfaces()))
          for (const a of l)
            if (!/^vEthernet/.test(n) && a.family === 'IPv4' && !a.internal && home(a.address))
              console.log(`On your phone (${n}): http://${a.address}:${port}`);
    });
