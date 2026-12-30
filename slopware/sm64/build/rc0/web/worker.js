// worker.js: one of the page's workers (or of web/node.mjs's): Pyodide, the C tools, the files; does one job of web/jobs.py after the other
'use strict';
const NODE = typeof process === 'object' && !!process.versions && !!process.versions.node;
let py, FS, said = [], C = {}, accel, romBytes;
const post = NODE ? (m, t) => require('worker_threads').parentPort.postMessage(m, t) : (m, t) => self.postMessage(m, t);
const listen = f => { if (NODE) require('worker_threads').parentPort.on('message', f); else self.onmessage = e => f(e.data); };
const dirOf = p => p.slice(0, p.lastIndexOf('/')) || '/';
const mkdirs = (F, d) => { if (!F.analyzePath(d).exists) { mkdirs(F, dirOf(d)); F.mkdir(d); } };
const put = (F, p, b) => { mkdirs(F, dirOf(p)); F.writeFile(p, b, { canOwn: true }); };

const bytes = n => { const b = n.contents; return !b ? new Uint8Array(0) : b.subarray ? b.subarray(0, n.usedBytes) : new Uint8Array(b); };      // an empty file has none

function boot(m) {
  if (NODE) { globalThis.require = require; globalThis.__filename = '/worker.js'; globalThis.__dirname = '/'; }
  for (const n in m.c) C[n] = { make: new Function(m.c[n].js + '\nreturn make;')(), module: m.c[n].module };
  // the few fast loops: no files, only its memory
  const M = {}; M.instantiateWasm = inst(m.accel.module); M.print = M.printErr = s => said.push(s); new Function(m.accel.js + '\nreturn make;')()(M); accel = M;
  globalThis.accelCall = (name, args) => {
    const at = [], given = args.map(a => { if (typeof a === 'number' || typeof a === 'bigint') return Number(a); const p = accel._malloc(a.byteLength + 16); accel.HEAPU8.set(new Uint8Array(a.buffer, a.byteOffset, a.byteLength), p); at.push([p, a]); return p; });
    const r = accel['_' + name](...given);
    for (const [p, a] of at) { new Uint8Array(a.buffer, a.byteOffset, a.byteLength).set(accel.HEAPU8.subarray(p, p + a.byteLength)); accel._free(p); }
    return r;
  };
  globalThis.runC = runC;
}
const inst = module => (imports, done) => { const i = new WebAssembly.Instance(module, imports); done(i, module); return i.exports; };

// runC: a C tool has its own small file system: what it is to read goes there, what it makes comes back. One instance each: its memory as it was at first, every time
// (a new one a time stays in memory until the collector comes: 45 GB)
function tool(name) {
  const T = C[name]; if (T.M) { const h = T.M.HEAPU8; if (h.length <= 1 << 28) { h.fill(0, T.was.length); h.set(T.was); T.M.stackRestore(T.stack); return T; } T.M = null; }
  const M = { noInitialRun: true, print: s => T.o.push(s), printErr: s => T.o.push(s), instantiateWasm: inst(T.module) }; T.o = []; T.make(M);
  const h = M.HEAPU8; let n = h.length; while (n && !h[n - 1]) n--; T.was = h.slice(0, n); T.stack = M.stackSave(); T.M = M; return T;
}
function runC(name, args, env, puts, outs) {
  const T = tool(name), M = T.M, F = M.FS, o = T.o = [];
  const text = s => { const b = new TextEncoder().encode(s + '\0'), p = M._malloc(b.length); M.HEAPU8.set(b, p); return p; };
  for (const e of env) { const k = e.indexOf('='); M._setenv(text(e.slice(0, k)), text(e.slice(k + 1)), 1); }
  for (const p of outs) mkdirs(F, p.endsWith('/') ? p.slice(0, -1) : dirOf(p));
  const isFile = p => { try { return p[0] === '/' && FS.isFile(FS.stat(p).mode); } catch (e) { return false; } };
  const isDir = p => { try { return p[0] === '/' && FS.isDir(FS.stat(p).mode); } catch (e) { return false; } };
  const had = new Set();
  for (const p of new Set([...args, ...puts])) if (isFile(p)) { mkdirs(F, dirOf(p)); F.writeFile(p, bytes(FS.lookupPath(p).node), { canOwn: true }); F.utime(p, 1000, 1000); had.add(p); } else if (isDir(p)) mkdirs(F, p);
  let bad = '';
  try { const r = M.callMain([...args]); if (r) bad = 'ended with ' + r; } catch (e) { if (!e || e.name !== 'ExitStatus') bad = String(e); else if (e.status) bad = 'ended with ' + e.status; }
  try { M._fflush(0); } catch (e) { bad = bad || String(e); }
  const back = p => { if (had.has(p) && F.stat(p).mtime.getTime() <= 1000) return; put(FS, p, bytes(F.lookupPath(p).node).slice()); };
  for (const p of outs) if (p.endsWith('/')) { for (const f of F.readdir(p.slice(0, -1))) if (f[0] !== '.' && F.isFile(F.stat(p + f).mode)) back(p + f); } else if (F.analyzePath(p).exists) back(p);
  // and its files away; what it left open too
  F.streams.forEach((s, i) => { if (s && i > 2) try { F.close(s); } catch (e) { /* gone */ } });
  const clear = d => { for (const f of F.readdir(d)) if (f !== '.' && f !== '..') { const p = (d === '/' ? '' : d) + '/' + f; if (/^\/(dev|proc|tmp)$/.test(p)) continue; if (F.isDir(F.stat(p).mode)) { clear(p); F.rmdir(p); } else F.unlink(p); } };
  clear('/home'); for (const p of had) if (F.analyzePath(p).exists) F.unlink(p);
  return bad && bad + ': ' + o.slice(-3).join(' | ');
}

async function start(m) {
  boot(m);
  // Pyodide asks for its files by name: here they are
  const files = m.pyodide, real = globalThis.fetch;
  if (NODE) {
    const fs = require('fs'), dir = m.dir; const { loadPyodide } = await import('file://' + dir + '/pyodide.mjs');
    py = await loadPyodide({ indexURL: dir, env: { HOME: '/home', OPENBLAS_NUM_THREADS: '1' }, stdout: s => said.push(s), stderr: s => said.push(s) });
  } else {
    globalThis.fetch = async u => { const n = String(u.url || u).split('/').pop(); if (files[n]) return new Response(files[n], { headers: { 'Content-Type': n.endsWith('.wasm') ? 'application/wasm' : 'application/octet-stream' } }); return real(u); };
    const geval = eval; geval(new TextDecoder().decode(files['pyodide.asm.js'])); geval(new TextDecoder().decode(files['pyodide.js']));
    py = await self.loadPyodide({ indexURL: 'https://nowhere.invalid/', env: { HOME: '/home' }, stdout: s => said.push(s), stderr: s => said.push(s) });
    globalThis.fetch = real;
  }
  for (const w of m.wheels) py.unpackArchive(w, 'whl');
  FS = py.FS; install(m.files);
  py.runPython(`import sys, os\nos.environ.update(TREE='/tree', ROMFILE='/rom.z64')\nsys.path.insert(0, '/web')`);
}
const install = l => { for (const [p, b] of l) put(FS, p, b); };
const outputs = l => l.map(p => { const n = FS.lookupPath(p).node; return [p, bytes(n).slice()]; });

listen(async m => {
  try {
    if (m.kind === 'start') { const t = Date.now(); await start(m); post({ kind: 'ready', ms: Date.now() - t }); }
    if (m.kind === 'files') install(m.files);
    if (m.kind === 'fill') {      // the source's data back from the cartridge: once, for all
      py.globals.set('_blob', py.toPy(m.blob)); const t = Date.now();
      const l = py.runPython(`import refill, accel, json\n_rom = open('/rom.z64', 'rb').read()\nrefill.tree(bytes(_blob), refill.pool(_rom, accel.mio0), '/home/sm64sa1/gba')\ndel _blob\nimport os\njson.dumps([d + '/' + f for d, _, fs in os.walk('/home/sm64sa1/gba') for f in fs])`);
      const out = outputs(JSON.parse(l)); post({ kind: 'filled', files: out, ms: Date.now() - t }, out.map(f => f[1].buffer));
    }
    if (m.kind === 'job') {
      install(m.files); const t = Date.now(); said = [];
      const l = JSON.parse(py.runPython(`import json, jobs, shim\nshim.TIMES.clear()\n_l = ${m.prof ? 'jobs.profiled' : 'jobs.do'}(${JSON.stringify(m.name)})\njson.dumps([_l, shim.TIMES])`));
      const out = outputs(l[0]); post({ kind: 'done', name: m.name, files: out, times: l[1], ms: Date.now() - t, heap: py._module.HEAP8.length }, out.map(f => f[1].buffer));
    }
  } catch (e) { post({ kind: 'failed', name: m.name || m.kind, why: String(e && e.message || e).slice(-1500) }); }
});
