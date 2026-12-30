// engine.js: gives the jobs to the workers, keeps their files. convert({ workers, parts, rom, plan, onProgress, keep }) -> the cartridge
'use strict';
async function convert(o) {
  const files = new Map(), madeBy = {}, state = {}, workers = [], plan = o.plan, t0 = Date.now(); let stop;
  const failed = new Promise((_, no) => { stop = e => no(e instanceof Error ? e : new Error(e)); }); failed.catch(() => {}); if (o.stopper) o.stopper(stop);
  const ask = (w, m, t) => new Promise(ok => { w.then_ = ok; w.post(m, t); });
  const make = () => { const w = o.worker(); w.has = new Set(); w.ran = new Set(); w.on(m => { if (m.kind === 'failed') return stop(`${m.name}: ${m.why}`); const f = w.then_; w.then_ = null; f && f(m); }, e => stop(e)); workers.push(w); return w; };
  const say = (what, x) => o.onProgress && o.onProgress(what, x);
  const run = (async () => {
    const all = Array.from({ length: o.workers }, make);
    let filled; const first = all[0], got = new Promise(r => { filled = r; });
    let done = 0; const names = Object.keys(plan), total = names.reduce((s, n) => s + plan[n][1], 0); let sum = 0;
    const idle = [], waiting = new Set(names); let finish; const over = new Promise(r => { finish = r; });
    const next = () => {
      while (idle.length) {
        let best = null; for (const n of waiting) if (plan[n][0].every(q => state[q] === 'done')) if (!best || o.after[n] > o.after[best]) best = n;
        if (!best) return; const i = idle.findLastIndex(w => plan[best][0].some(q => w.ran.has(q))), w = idle.splice(i < 0 ? idle.length - 1 : i, 1)[0]; waiting.delete(best); go(w, best);      // who made what it needs has more of it ready
      }
    };
    const go = async (w, n) => {
      say('job', { name: n, on: true }); const l = [], need = new Set(plan[n][0]);
      for (const q of need) if (!w.has.has(q)) { w.has.add(q); for (const p of madeBy[q]) l.push([p, files.get(p).b]); }
      const m = await ask(w, { kind: 'job', name: n, files: l, prof: o.prof }); madeBy[n] = m.files.map(f => f[0]); for (const [p, b] of m.files) files.set(p, { b, n });
      w.has.add(n); w.ran.add(n); state[n] = 'done'; sum += plan[n][1]; done++; say('job', { name: n, on: false, ms: m.ms, times: m.times, heap: m.heap, part: sum / total, files: m.files });
      if (done === names.length) return finish(); idle.push(w); next();
    };
    for (const n in o.done || {}) { waiting.delete(n); state[n] = 'done'; done++; sum += plan[n][1]; madeBy[n] = o.done[n].map(f => f[0]); for (const [p, b] of o.done[n]) files.set(p, { b, n }); }      // web/node.mjs: those of an earlier run
    await Promise.all(all.map(async (w, i) => {
      const m = await ask(w, o.start(i)); say('ready', { i, ms: m.ms });
      if (i === 0) { const f = await ask(w, { kind: 'fill', blob: o.blob }); say('filled', { ms: f.ms, n: f.files.length }); filled(f.files); }
      else { const f = await got; w.post({ kind: 'files', files: f }); }
      idle.push(w); next();
    }));
    await over; return files.has('/home/sm64sa1/out.sfc') ? files.get('/home/sm64sa1/out.sfc').b : null;
  })();
  try { return await Promise.race([run, failed]); } finally { workers.forEach(w => w.end()); }
}
// how much there is to do behind each job: the longest way first
function ways(plan) { const users = {}, r = {}; for (const n in plan) for (const q of plan[n][0]) (users[q] = users[q] || []).push(n); const f = n => r[n] !== undefined ? r[n] : (r[n] = plan[n][1] + Math.max(0, ...(users[n] || []).map(f))); Object.keys(plan).forEach(f); return r; }
// the cartridge: any of the three orders of bytes; and what is packed in it, as web/refill.py's pool()
function normal(b) {
  const h = b[0] << 24 >>> 0 | b[1] << 16 | b[2] << 8 | b[3]; if ((h >>> 0) === 0x80371240) return b.slice(); const r = new Uint8Array(b.length);
  if ((h >>> 0) === 0x37804012) { for (let i = 0; i + 1 < b.length; i += 2) { r[i] = b[i + 1]; r[i + 1] = b[i]; } return r; }
  if ((h >>> 0) === 0x40123780) { for (let i = 0; i + 3 < b.length; i += 4) { r[i] = b[i + 3]; r[i + 1] = b[i + 2]; r[i + 2] = b[i + 1]; r[i + 3] = b[i]; } return r; }
  return null;
}
function pool(rom) {
  const parts = [rom]; let total = rom.length; const u = i => rom[i] * 16777216 + (rom[i + 1] << 16 | rom[i + 2] << 8 | rom[i + 3]);
  for (let at = 0; at + 16 < rom.length; at += 4) if (rom[at] === 77 && rom[at + 1] === 73 && rom[at + 2] === 79 && rom[at + 3] === 48) {
    const n = u(at + 4), out = new Uint8Array(n + 15 & ~15); let c = at + u(at + 8), r = at + u(at + 12), i = 0, k = 0;
    while (i < n) { if (rom[at + 16 + (k >> 3)] & 128 >> (k & 7)) out[i++] = rom[r++]; else { const v = rom[c] << 8 | rom[c + 1], d = (v & 4095) + 1; c += 2; for (let l = (v >> 12) + 3; l && i < n; l--, i++) out[i] = out[i - d]; } k++; }
    parts.push(out); total += out.length;
  }
  const p = new Uint8Array(total); let i = 0; for (const q of parts) { p.set(q, i); i += q.length; } return p;
}
// web/delta.py's files: the cartridge's pieces put in again
function undelta(d, p) {
  const n = d[4] | d[5] << 8 | d[6] << 16 | d[7] << 24, out = new Uint8Array(n), A = new Uint8Array(256), B = new Uint8Array(256); let i = 8, o = 0;
  for (const [f, l] of [[0, "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz'."], [0x6F, ','], [0x9E, ' -'], [0xE1, '('], [0xE3, ')+&:'], [0xF2, '!'], [0xF4, '?']]) for (let k = 0; k < l.length; k++) A[f + k] = l.charCodeAt(k);
  for (let c = 65; c < 91; c++) B[c] = c + 32; B[32] = 95; B[46] = 46;
  const num = () => { let r = 0, s = 1; for (;;) { const c = d[i++]; r += (c & 127) * s; s *= 128; if (c < 128) return r; } };
  while (o < n) {
    const l = num(), m = num(), q = m ? num() : 0, w = q % 5, a = (q - w) / 5; out.set(d.subarray(i, i + l), o); i += l; o += l;
    for (let k = 0; k < m; k++) out[o++] = w === 0 ? p[a + k] : w === 1 ? p[a + k ^ 1] : w === 2 ? p[a + k ^ 3] : (w === 3 ? A : B)[p[a + k]];
  }
  return out;
}
const unpack = b => { const l = [], v = new DataView(b.buffer, b.byteOffset, b.byteLength), t = new TextDecoder(); let i = 0; while (i < b.length) { const j = b.indexOf(0, i), n = v.getUint32(j + 1, true); l.push([t.decode(b.subarray(i, j)), b.slice(j + 5, j + 5 + n)]); i = j + 5 + n; } return l; };
if (typeof module !== 'undefined') module.exports = { convert, ways, normal, pool, undelta, unpack };
