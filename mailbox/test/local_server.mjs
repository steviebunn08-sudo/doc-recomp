// Runs mailbox/worker.js on this PC, with Node's own SQLite standing in for Cloudflare's D1. Nothing is downloaded.
//   node mailbox/test/local_server.mjs [port] [folder]
// folder: every POST is also written there byte for byte (<n>.headers.txt, <n>.body). The file <folder>/answer with a
// number in it makes the server answer every POST with that status; "hang" in it: never answer. Listens on 127.0.0.1.
import { createServer } from 'node:http';
import { DatabaseSync } from 'node:sqlite';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import worker from '../worker.js';

// The part of D1 the worker uses.
export class LocalD1 {
  constructor(file = ':memory:') {
    this.db = new DatabaseSync(file);
  }
  prepare(sql) {
    const db = this.db;
    const make = (args) => ({
      bind: (...a) => make(a),
      run: async () => ({ meta: { changes: Number(db.prepare(sql).run(...args).changes) } }),
      first: async () => db.prepare(sql).get(...args) ?? null,
      all: async () => ({ results: db.prepare(sql).all(...args) }),
    });
    return make([]);
  }
  async batch(list) {
    this.db.exec('BEGIN');
    try {
      const out = [];
      for (const s of list) out.push(await s.run());
      this.db.exec('COMMIT');
      return out;
    } catch (e) {
      this.db.exec('ROLLBACK');
      throw e;
    }
  }
}

export function serve(port, folder, env) {
  let n = 0;
  if (folder) mkdirSync(folder, { recursive: true });
  const server = createServer(async (req, res) => {
    const parts = [];
    for await (const p of req) parts.push(p);
    const body = Buffer.concat(parts);
    if (folder && req.method === 'POST') {
      const name = join(folder, String(++n));
      const raw = [];
      for (let i = 0; i < req.rawHeaders.length; i += 2) raw.push(req.rawHeaders[i] + ': ' + req.rawHeaders[i + 1]);
      writeFileSync(name + '.headers.txt', `${req.method} ${req.url} HTTP/${req.httpVersion}\n${raw.join('\n')}\n`);
      writeFileSync(name + '.body', body);
      const how = existsSync(join(folder, 'answer')) ? readFileSync(join(folder, 'answer'), 'utf8').trim() : '';
      if (how === 'hang') return;
      if (how) {
        res.writeHead(Number(how));
        return res.end('test answer\n');
      }
    }
    const headers = new Headers(req.headers);
    if (!headers.has('CF-Connecting-IP')) headers.set('CF-Connecting-IP', '192.0.2.1');
    const request = new Request(`http://127.0.0.1:${port}${req.url}`, {
      method: req.method,
      headers,
      body: ['GET', 'HEAD'].includes(req.method) ? undefined : body,
    });
    const r = await worker.fetch(request, env);
    res.writeHead(r.status, Object.fromEntries(r.headers));
    res.end(Buffer.from(await r.arrayBuffer()));
  });
  return new Promise((done) => server.listen(port, '127.0.0.1', () => done(server)));
}

if (process.argv[1]?.endsWith('local_server.mjs')) {
  const port = Number(process.argv[2] || 8799);
  await serve(port, process.argv[3], { DB: new LocalD1(), READ_KEY: 'local-test-password-only' });
  console.log(`mailbox on http://127.0.0.1:${port}/ (password: local-test-password-only)`);
}
