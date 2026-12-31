// Shows the game on this computer:  node serve.mjs [port] [page]   then open http://localhost:5180
import fs from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import {fileURLToPath} from 'node:url';

const port = +process.argv[2] || 5180, root = path.dirname(fileURLToPath(import.meta.url));
const page = path.join(root, process.argv[3] || 'index.html');
http.createServer((q, a) => {
      if (new URL(q.url, 'http://x').pathname !== '/') return a.writeHead(404).end();
      a.writeHead(200, {'content-type': 'text/html; charset=utf-8', 'cache-control': 'no-store'});
      fs.createReadStream(page).pipe(a);
    })
    .listen(port, '127.0.0.1', () => console.log(`http://localhost:${port}`));
