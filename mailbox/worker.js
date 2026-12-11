// The DoC Recomp log mailbox (docs/plans/log-collector.md): a Cloudflare Worker with a D1 database.
//
//   POST /v1/log                 anyone: one log, plain text, with its random code in X-Log-Id
//   POST /v1/delete              anyone who has the codes: one code per line
//   GET  /                       the reading page (empty until the password is typed)
//   GET  /v1/admin/list, /v1/admin/log/<id>, POST /v1/admin/delete   the developer, with the password
//
// Bindings: DB (D1) and the secret READ_KEY (at least 20 characters). No secret is in this file or in the launcher, so
// anyone can post: everything that comes in is limited and treated as junk until read. Tables are made on first use.

const MAX_BODY = 256 * 1024;
const KEEP_DAYS = 30;
const PER_SENDER_A_DAY = 30;
const WRONG_KEYS_A_DAY = 20;
const DELETES_A_DAY = 30;
const LOGS_A_DAY = 300;
const BYTES_A_DAY = 30 * 1024 * 1024;
const BYTES_IN_ALL = 300 * 1024 * 1024;
const FIRST_LINE = 'DoC Recomp log 1';
const DAY_MS = 86400000;

const TABLES = [
  `CREATE TABLE IF NOT EXISTS logs (id TEXT PRIMARY KEY, received INTEGER NOT NULL, day TEXT NOT NULL,
     kind TEXT NOT NULL, version TEXT NOT NULL, size INTEGER NOT NULL, body TEXT NOT NULL)`,
  `CREATE INDEX IF NOT EXISTS logs_received ON logs (received)`,
  `CREATE TABLE IF NOT EXISTS days (day TEXT PRIMARY KEY, salt TEXT NOT NULL, logs INTEGER NOT NULL, bytes INTEGER NOT NULL)`,
  `CREATE TABLE IF NOT EXISTS senders (day TEXT NOT NULL, who TEXT NOT NULL, what TEXT NOT NULL, n INTEGER NOT NULL,
     PRIMARY KEY (day, who, what))`,
];
let tablesReady = false;

const dayOf = (ms) => new Date(ms).toISOString().slice(0, 10);
const hex = (buffer) => [...new Uint8Array(buffer)].map((b) => b.toString(16).padStart(2, '0')).join('');
const sha256 = async (text) => hex(await crypto.subtle.digest('SHA-256', new TextEncoder().encode(text)));

function answer(status, text, type = 'text/plain; charset=utf-8', extra = {}) {
  return new Response(text, {
    status,
    headers: {
      'Content-Type': type,
      'Cache-Control': 'no-store',
      'X-Content-Type-Options': 'nosniff',
      'Referrer-Policy': 'no-referrer',
      'X-Robots-Tag': 'noindex',
      ...extra,
    },
  });
}

async function ready(db) {
  if (tablesReady) return;
  await db.batch(TABLES.map((t) => db.prepare(t)));
  tablesReady = true;
}

// Today's line in `days`, made with a fresh salt the first time.
async function today(db, now) {
  const day = dayOf(now);
  await db
    .prepare('INSERT OR IGNORE INTO days (day, salt, logs, bytes) VALUES (?, ?, 0, 0)')
    .bind(day, hex(crypto.getRandomValues(new Uint8Array(16))))
    .run();
  return db.prepare('SELECT day, salt, logs, bytes FROM days WHERE day = ?').bind(day).first();
}

// An IPv6 user has a whole /64 of addresses: count those as one.
function addressOf(request) {
  const ip = request.headers.get('CF-Connecting-IP') || 'unknown';
  if (!ip.includes(':')) return ip;
  const [head, tail] = ip.split('::');
  const left = head ? head.split(':') : [];
  const right = tail ? tail.split(':') : [];
  const full = ip.includes('::')
    ? [...left, ...Array(Math.max(0, 8 - left.length - right.length)).fill('0'), ...right]
    : left;
  return full.slice(0, 4).map((g) => g.replace(/^0+(?=.)/, '')).join(':');
}

const senderOf = async (request, t) => (await sha256(t.salt + '|' + addressOf(request))).slice(0, 32);

async function countOf(db, t, who, what) {
  const row = await db.prepare('SELECT n FROM senders WHERE day = ? AND who = ? AND what = ?').bind(t.day, who, what).first();
  return row ? row.n : 0;
}
const addOne = (db, t, who, what) =>
  db
    .prepare(
      'INSERT INTO senders (day, who, what, n) VALUES (?, ?, ?, 1) ON CONFLICT (day, who, what) DO UPDATE SET n = n + 1'
    )
    .bind(t.day, who, what);

async function cleanUp(db, now) {
  await db.batch([
    db.prepare('DELETE FROM logs WHERE received < ?').bind(now - KEEP_DAYS * DAY_MS),
    db.prepare('DELETE FROM senders WHERE day < ?').bind(dayOf(now)),
    db.prepare("UPDATE days SET salt = '' WHERE day < ? AND salt <> ''").bind(dayOf(now)),
    db.prepare('DELETE FROM days WHERE day < ?').bind(dayOf(now - (KEEP_DAYS + 1) * DAY_MS)),
  ]);
}

// Reads at most `limit` bytes; null when there are more.
async function readLimited(request, limit) {
  const said = Number(request.headers.get('Content-Length') || 0);
  if (said > limit) return null;
  if (!request.body) return new Uint8Array(0);
  const parts = [];
  let size = 0;
  for await (const part of request.body) {
    size += part.byteLength;
    if (size > limit) return null;
    parts.push(part);
  }
  const all = new Uint8Array(size);
  let at = 0;
  for (const part of parts) {
    all.set(part, at);
    at += part.byteLength;
  }
  return all;
}

const asText = (bytes) => {
  try {
    const text = new TextDecoder('utf-8', { fatal: true, ignoreBOM: true }).decode(bytes);
    return text.includes('\0') ? null : text;
  } catch {
    return null;
  }
};

// "kind: crash" from the first lines, only plain characters.
const field = (text, name) => {
  const m = new RegExp('^' + name + ': ([A-Za-z0-9 .,()-]{1,40})\\r?$', 'm').exec(text.slice(0, 1000));
  return m ? m[1] : '?';
};

async function takeLog(request, env, now) {
  const id = request.headers.get('X-Log-Id') || '';
  if (!/^[0-9a-f]{32}$/.test(id)) return answer(400, 'no log code\n');
  if (!(request.headers.get('Content-Type') || '').startsWith('text/plain')) return answer(415, 'plain text only\n');
  const db = env.DB;
  const t = await today(db, now);
  const who = await senderOf(request, t);
  if ((await countOf(db, t, who, 'log')) >= PER_SENDER_A_DAY) return answer(429, 'too many logs today\n');
  const bytes = await readLimited(request, MAX_BODY);
  if (bytes === null) return answer(413, 'the log is too long\n');
  const text = asText(bytes);
  if (text === null || !(text.startsWith(FIRST_LINE + '\n') || text.startsWith(FIRST_LINE + '\r\n')))
    return answer(400, 'not a DoC Recomp log\n');
  const all = await db.prepare('SELECT COALESCE(SUM(bytes), 0) AS bytes FROM days').first();
  if (t.logs >= LOGS_A_DAY || t.bytes + bytes.length > BYTES_A_DAY || all.bytes + bytes.length > BYTES_IN_ALL)
    return answer(503, 'the mailbox is full, try another day\n');
  // One batch is one transaction: a code used twice fails as a whole.
  try {
    await db.batch([
      db
        .prepare('INSERT INTO logs (id, received, day, kind, version, size, body) VALUES (?, ?, ?, ?, ?, ?, ?)')
        .bind(id, now, t.day, field(text, 'kind'), field(text, 'version'), bytes.length, text),
      db.prepare('UPDATE days SET logs = logs + 1, bytes = bytes + ? WHERE day = ?').bind(bytes.length, t.day),
      addOne(db, t, who, 'log'),
    ]);
  } catch (e) {
    if (String(e).includes('UNIQUE')) return answer(409, 'this log is here already\n');
    throw e;
  }
  await cleanUp(db, now);
  return answer(201, 'thank you\n');
}

// Deletes the logs with these codes and gives their room back.
async function deleteLogs(db, ids) {
  let gone = 0;
  for (let i = 0; i < ids.length; i += 50) {
    const some = ids.slice(i, i + 50);
    const marks = some.map(() => '?').join(',');
    const results = await db.batch([
      db
        .prepare(
          `UPDATE days SET bytes = bytes - (SELECT COALESCE(SUM(size), 0) FROM logs WHERE logs.day = days.day AND id IN (${marks}))
           WHERE day IN (SELECT day FROM logs WHERE id IN (${some.map(() => '?').join(',')}))`
        )
        .bind(...some, ...some),
      db.prepare(`DELETE FROM logs WHERE id IN (${marks})`).bind(...some),
    ]);
    gone += results[1].meta.changes;
  }
  return gone;
}

async function readCodes(request) {
  const bytes = await readLimited(request, 20000);
  const text = bytes === null ? null : asText(bytes);
  if (text === null) return null;
  const ids = [...new Set(text.split(/\s+/).filter((l) => l))];
  return ids.length && ids.length <= 500 && ids.every((i) => /^[0-9a-f]{32}$/.test(i)) ? ids : null;
}

async function takeDelete(request, env, now) {
  const t = await today(env.DB, now);
  const who = await senderOf(request, t);
  if ((await countOf(env.DB, t, who, 'delete')) >= DELETES_A_DAY) return answer(429, 'too many tries today\n');
  await addOne(env.DB, t, who, 'delete').run();
  const ids = await readCodes(request);
  if (!ids) return answer(400, 'one log code per line\n');
  return answer(200, 'deleted ' + (await deleteLogs(env.DB, ids)) + '\n');
}

async function admin(request, env, url, now) {
  const key = env.READ_KEY || '';
  if (key.length < 20) return answer(503, 'READ_KEY is not set, or shorter than 20 characters\n');
  const t = await today(env.DB, now);
  const who = await senderOf(request, t);
  if ((await countOf(env.DB, t, who, 'wrong key')) >= WRONG_KEYS_A_DAY) return answer(429, 'too many wrong passwords today\n');
  const given = /^Bearer (.+)$/.exec(request.headers.get('Authorization') || '');
  // Compared as hashes, so the time it takes says nothing about the password.
  if (!given || (await sha256(given[1])) !== (await sha256(key))) {
    if (given) await addOne(env.DB, t, who, 'wrong key').run();
    return answer(401, 'wrong password\n');
  }
  if (request.method === 'GET' && url.pathname === '/v1/admin/list') {
    await cleanUp(env.DB, now);
    const rows = await env.DB.prepare(
      'SELECT id, received, kind, version, size FROM logs ORDER BY received DESC LIMIT 1000'
    ).all();
    const used = await env.DB.prepare('SELECT COALESCE(SUM(bytes), 0) AS bytes FROM days').first();
    return answer(200, JSON.stringify({ logs: rows.results, used: used.bytes, room: BYTES_IN_ALL }), 'application/json');
  }
  const one = /^\/v1\/admin\/log\/([0-9a-f]{32})$/.exec(url.pathname);
  if (request.method === 'GET' && one) {
    const row = await env.DB.prepare('SELECT body FROM logs WHERE id = ?').bind(one[1]).first();
    return row ? answer(200, row.body) : answer(404, 'no such log\n');
  }
  if (request.method === 'POST' && url.pathname === '/v1/admin/delete') {
    const ids = await readCodes(request);
    return ids ? answer(200, 'deleted ' + (await deleteLogs(env.DB, ids)) + '\n') : answer(400, 'one log code per line\n');
  }
  return answer(404, 'not found\n');
}

const PAGE = `<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>DoC Recomp logs</title><style>
*{box-sizing:border-box}body{margin:0;background:#120808;color:#eae4de;font:15px/1.5 "Segoe UI",system-ui,sans-serif}
header{padding:14px 20px;border-bottom:2px solid #de6c54;display:flex;gap:10px;align-items:center;flex-wrap:wrap}
h1{font-size:20px;margin:0 auto 0 0;color:#d8b24c}button,input,select{font:inherit;color:inherit;background:#2e100f;
border:1px solid #802a22;padding:6px 12px}button{cursor:pointer}button:hover,tr.row:hover{background:#4a1815}
:focus-visible{outline:2px solid #d8b24c}main{display:grid;grid-template-columns:minmax(340px,2fr) 5fr;height:calc(100vh - 62px)}
#left,pre{overflow:auto;margin:0}pre{padding:14px 18px;white-space:pre-wrap;word-break:break-word;border-left:1px solid #802a22;
font:13px/1.45 Consolas,monospace}table{border-collapse:collapse;width:100%}td,th{text-align:left;padding:6px 10px;
border-bottom:1px solid #3a1614}th{color:#a08c84;font-weight:normal}tr.row{cursor:pointer}tr.on{background:#4a1815}
#say{color:#de6c54}#login{max-width:420px;margin:15vh auto;padding:0 20px}#login input{width:100%;margin:8px 0}
[hidden]{display:none!important}@media(max-width:800px){main{grid-template-columns:1fr;height:auto}pre{border-left:0}}
</style></head><body>
<form id="login"><h1>DoC Recomp logs</h1><label for="key">Password</label>
<input id="key" type="password" autocomplete="current-password" autofocus><button>Open</button><p id="wrong" role="alert"></p></form>
<div id="app" hidden><header><h1>DoC Recomp logs</h1><span id="say" role="status"></span>
<select id="kind" aria-label="Kind"><option value="">All kinds</option></select>
<button id="again">Refresh</button><button id="save">Save shown as one file</button><button id="del">Delete ticked</button></header>
<main><div id="left"><table><thead><tr><th><input type="checkbox" id="all" aria-label="Tick all"></th><th>When</th><th>What</th><th>Version</th><th>Size</th></tr></thead>
<tbody id="rows"></tbody></table></div><pre id="text" tabindex="0">Choose a log on the left.</pre></main></div>
<script>
const $=(i)=>document.getElementById(i);let key='',logs=[],shown=[];
const ask=async(path,body)=>{const r=await fetch(path,{method:body===undefined?'GET':'POST',body,headers:{Authorization:'Bearer '+key}});
if(!r.ok)throw new Error((await r.text()).trim()||r.status);return r};
const cell=(tr,t)=>{const d=document.createElement('td');if(t instanceof Node)d.append(t);else d.textContent=t;tr.append(d)};
function draw(){const k=$('kind').value;shown=logs.filter(l=>!k||l.kind===k);$('rows').replaceChildren(...shown.map(l=>{
const tr=document.createElement('tr');tr.className='row';tr.tabIndex=0;const c=document.createElement('input');c.type='checkbox';
c.value=l.id;c.setAttribute('aria-label','Tick');c.onclick=e=>e.stopPropagation();cell(tr,c);cell(tr,new Date(l.received).toLocaleString());
cell(tr,l.kind);cell(tr,l.version);cell(tr,Math.ceil(l.size/1024)+' KB');
const open=async()=>{document.querySelectorAll('tr.on').forEach(x=>x.classList.remove('on'));tr.classList.add('on');
try{$('text').textContent=await(await ask('/v1/admin/log/'+l.id)).text();$('text').scrollTop=0}catch(e){$('say').textContent=e.message}};
tr.onclick=open;tr.onkeydown=e=>{if(e.key==='Enter'&&e.target===tr)open()};return tr}));$('all').checked=false}
async function load(){const a=await(await ask('/v1/admin/list')).json();logs=a.logs;const was=$('kind').value;
$('kind').replaceChildren(new Option('All kinds',''),...[...new Set(logs.map(l=>l.kind))].sort().map(k=>new Option(k,k)));
$('kind').value=[...$('kind').options].some(o=>o.value===was)?was:'';
$('say').textContent=logs.length+' logs, '+(a.used/1048576).toFixed(1)+' of '+Math.round(a.room/1048576)+' MB';draw()}
$('login').onsubmit=async e=>{e.preventDefault();key=$('key').value.trim();try{await load();$('login').hidden=true;$('app').hidden=false;$('key').value=''}
catch(x){$('wrong').textContent=x.message}};
const tried=f=>async()=>{try{await f()}catch(e){$('say').textContent=e.message}};
$('again').onclick=tried(load);$('kind').onchange=draw;
$('all').onchange=()=>document.querySelectorAll('#rows input').forEach(c=>c.checked=$('all').checked);
$('del').onclick=tried(async()=>{const ids=[...document.querySelectorAll('#rows input:checked')].map(c=>c.value);
if(!ids.length||!confirm('Delete '+ids.length+' log(s) for good?'))return;
for(let i=0;i<ids.length;i+=500)await ask('/v1/admin/delete',ids.slice(i,i+500).join('\\n'));$('text').textContent='';await load()});
$('save').onclick=tried(async()=>{const parts=[];for(const l of shown){$('say').textContent='Reading '+(parts.length+1)+' of '+shown.length;
parts.push('########## '+new Date(l.received).toISOString()+'  '+l.id+'\\n'+await(await ask('/v1/admin/log/'+l.id)).text())}
const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([parts.join('\\n\\n')],{type:'text/plain'}));
a.download='doc-recomp-logs.txt';a.click();URL.revokeObjectURL(a.href);await load()});
</script></body></html>`;

let pagePolicy = '';
async function page() {
  if (!pagePolicy) {
    // Only this page's own script runs: named by its hash.
    const script = /<script>([\s\S]*)<\/script>/.exec(PAGE)[1];
    const digest = await crypto.subtle.digest('SHA-256', new TextEncoder().encode(script));
    const b64 = btoa(String.fromCharCode(...new Uint8Array(digest)));
    pagePolicy = `default-src 'none'; script-src 'sha256-${b64}'; style-src 'unsafe-inline'; connect-src 'self'; form-action 'none'; base-uri 'none'; frame-ancestors 'none'`;
  }
  return answer(200, PAGE, 'text/html; charset=utf-8', { 'Content-Security-Policy': pagePolicy });
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    const now = Date.now();
    if (url.protocol === 'http:' && !['127.0.0.1', 'localhost'].includes(url.hostname)) return answer(403, 'https only\n');
    try {
      if (url.pathname === '/' && request.method === 'GET') return await page();
      if (!url.pathname.startsWith('/v1/')) return answer(404, 'not found\n');
      await ready(env.DB);
      if (url.pathname === '/v1/log' && request.method === 'POST') return await takeLog(request, env, now);
      if (url.pathname === '/v1/delete' && request.method === 'POST') return await takeDelete(request, env, now);
      if (url.pathname.startsWith('/v1/admin/')) return await admin(request, env, url, now);
      return answer(404, 'not found\n');
    } catch {
      return answer(500, 'the mailbox has a problem\n');
    }
  },
  async scheduled(event, env) {
    await ready(env.DB);
    await cleanUp(env.DB, Date.now());
  },
};
