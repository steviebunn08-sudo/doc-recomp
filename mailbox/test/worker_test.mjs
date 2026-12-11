// node --test mailbox/test/worker_test.mjs
import test from 'node:test';
import assert from 'node:assert/strict';
import worker from '../worker.js';
import { LocalD1 } from './local_server.mjs';

const KEY = 'a-long-test-password-0123';
const db = new LocalD1();
const env = { DB: db, READ_KEY: KEY };
const id = () => [...crypto.getRandomValues(new Uint8Array(16))].map((b) => b.toString(16).padStart(2, '0')).join('');
const LOG = 'DoC Recomp log 1\r\nkind: crash\r\nversion: 0.1.2\r\n\r\n[crash] here\r\n';
let last = 1;
const anyIp = () => `198.51.${last >> 8}.${last++ & 255}`;
const call = (path, { ip = anyIp(), base = 'https://box.example', ...o } = {}) =>
  worker.fetch(new Request(base + path, { ...o, headers: { 'CF-Connecting-IP': ip, ...o.headers } }), env);
const send = (body = LOG, { code = id(), ip, type = 'text/plain; charset=utf-8' } = {}) =>
  call('/v1/log', { method: 'POST', body, ip, headers: { 'X-Log-Id': code, 'Content-Type': type } });
const admin = (path, o = {}, key = KEY, ip) =>
  call('/v1/admin/' + path, { ...o, ip, headers: { Authorization: 'Bearer ' + key } });
const list = async () => JSON.parse(await (await admin('list')).text());

test('a log goes in and comes out unchanged', async () => {
  const code = id();
  assert.equal((await send(LOG, { code })).status, 201);
  const l = await list();
  assert.equal(l.logs.length, 1);
  assert.deepEqual([l.logs[0].kind, l.logs[0].version, l.logs[0].size], ['crash', '0.1.2', LOG.length]);
  assert.equal(await (await admin('log/' + code)).text(), LOG);
  assert.equal((await send(LOG, { code })).status, 409);
});

test('only the password reads', async () => {
  const code = (await list()).logs[0].id;
  for (const path of ['list', 'log/' + code]) {
    assert.equal((await call('/v1/admin/' + path)).status, 401);
    assert.equal((await admin(path, {}, 'wrong')).status, 401);
  }
  assert.equal((await call('/v1/log/' + code)).status, 404);
  assert.equal((await call('/v1/log')).status, 404);
  assert.equal((await admin('delete', { method: 'POST', body: code }, 'wrong')).status, 401);
  for (let i = 0; i < 20; ++i) await admin('list', {}, 'wrong', '203.0.113.9');
  assert.equal((await admin('list', {}, 'wrong', '203.0.113.9')).status, 429);
  assert.equal((await admin('list', {}, KEY, '203.0.113.9')).status, 429);
  const short = await worker.fetch(new Request('https://box.example/v1/admin/list', { headers: { Authorization: 'Bearer ' } }), { DB: db });
  assert.equal(short.status, 503);
});

test('junk is refused', async () => {
  assert.equal((await send('hello')).status, 400);
  assert.equal((await send(LOG + '\0')).status, 400);
  assert.equal((await send(new Uint8Array([...new TextEncoder().encode(LOG), 0xff]))).status, 400);
  assert.equal((await send(LOG, { code: 'x' })).status, 400);
  assert.equal((await send(LOG, { type: 'image/png' })).status, 415);
  assert.equal((await send(LOG + 'x'.repeat(256 * 1024))).status, 413);
  const stream = new ReadableStream({
    start(c) {
      c.enqueue(new TextEncoder().encode(LOG));
      for (let i = 0; i < 5; ++i) c.enqueue(new Uint8Array(65536).fill(65));
      c.close();
    },
  });
  const r = await worker.fetch(
    new Request('https://box.example/v1/log', { method: 'POST', body: stream, duplex: 'half', headers: { 'X-Log-Id': id(), 'Content-Type': 'text/plain' } }),
    env
  );
  assert.equal(r.status, 413);
  assert.equal((await call('/', { base: 'http://box.example' })).status, 403);
  const code = id();
  await send('DoC Recomp log 1\nkind: <script>alert(1)</script>\nversion: 1\n', { code });
  assert.equal((await list()).logs.find((l) => l.id === code).kind, '?');
});

test('one sender is limited, an IPv6 network counts as one', async () => {
  for (let i = 0; i < 30; ++i) assert.equal((await send(LOG, { ip: `2001:db8:1:2::${i + 1}` })).status, 201);
  assert.equal((await send(LOG, { ip: '2001:0db8:1:2:aaaa:1:1:1' })).status, 429);
  assert.equal((await send(LOG, { ip: '2001:db8:1:3::1' })).status, 201);
  const rows = db.db.prepare('SELECT who FROM senders').all();
  assert.ok(rows.every((r) => /^[0-9a-f]{32}$/.test(r.who)));
});

test('a player deletes with the codes, and the room comes back', async () => {
  const codes = [id(), id()];
  const before = (await list()).used;
  for (const code of codes) await send(LOG, { code });
  const r = await call('/v1/delete', { method: 'POST', body: codes.join('\r\n') + '\r\n' });
  assert.equal(await r.text(), 'deleted 2\n');
  assert.equal((await list()).used, before);
  assert.equal((await admin('log/' + codes[0])).status, 404);
  assert.equal((await call('/v1/delete', { method: 'POST', body: '%' })).status, 400);
});

test('old logs go by themselves, and the senders of yesterday', async () => {
  const code = id();
  await send(LOG, { code });
  db.db.prepare('UPDATE logs SET received = received - 31 * 86400000 WHERE id = ?').run(code);
  db.db.prepare('UPDATE days SET bytes = bytes - ?').run(LOG.length); // its day would be gone too
  db.db.prepare("INSERT INTO senders VALUES ('2020-01-01', 'x', 'log', 1)").run();
  db.db.prepare("INSERT INTO days VALUES ('2020-01-01', 'salt', 1, 1)").run();
  await worker.scheduled({}, env);
  assert.equal((await admin('log/' + code)).status, 404);
  assert.equal(db.db.prepare("SELECT COUNT(*) AS n FROM senders WHERE day = '2020-01-01'").get().n, 0);
  assert.equal(db.db.prepare("SELECT COUNT(*) AS n FROM days WHERE day = '2020-01-01'").get().n, 0);
});

test('the mailbox says no when it is full, and the developer can empty it', async () => {
  let status;
  for (let i = 0; i < 400 && status !== 503; ++i) status = (await send()).status;
  assert.equal(status, 503);
  const ids = (await list()).logs.map((l) => l.id);
  assert.equal(await (await admin('delete', { method: 'POST', body: ids.join('\n') })).text(), `deleted ${ids.length}\n`);
  assert.deepEqual([(await list()).logs.length, (await list()).used], [0, 0]);
});

test('the page runs only its own script', async () => {
  const r = await call('/');
  assert.equal(r.status, 200);
  assert.match(r.headers.get('Content-Security-Policy'), /script-src 'sha256-/);
});
