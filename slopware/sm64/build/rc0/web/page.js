'use strict';
const $ = i => document.getElementById(i), WANT = { rom: '9bef1128717f958171a4afac3ed78ee2bb4e86ce', out: '//SHA' };
const hex = async b => [...new Uint8Array(await crypto.subtle.digest('SHA-1', b))].map(x => x.toString(16).padStart(2, '0')).join('');
let busy = false, packed = null;
const cores = navigator.hardwareConcurrency || 4, mem = navigator.deviceMemory || 8, asked = +new URLSearchParams(location.search).get('workers');
let many = asked >= 1 ? Math.min(16, Math.floor(asked)) : Math.max(1, Math.min(8, cores - 1, mem));
let halt = null, last = null, kept = {};      // kept: the finished jobs, for going on after a cancel
const see = n => { for (const i of ['pick', 'work', 'save']) $(i).hidden = i !== n; }, log = s => console.debug(s);
async function take(f) {
  if (busy || !f) return; busy = true; last = f; $('bad').textContent = '';
  try {
    const b = normal(new Uint8Array(await f.arrayBuffer())); if (!b || b.length !== 8388608 || await hex(b) !== WANT.rom) throw new Error('Not an unmodified SM64 USA ROM.');
    see('work');
    for (;;) try { await build(b); break; } catch (e) { log(String(e && e.stack || e)); if (e.message === 'Cancelled.') throw e; if (!/memory|allocation/i.test(String(e))) throw new Error('Failed: ' + String(e && e.message || e).slice(0, 200)); if (many < 2) throw new Error('Not enough memory.'); many >>= 1; }
    kept = {}; see('save'); $('save').focus();
  } catch (e) { see('pick'); $('bad').textContent = e.message; $('go').textContent = Object.keys(kept).length ? 'Resume' : 'Choose SM64 USA ROM'; window.result = { error: e.message }; }
  busy = false; $('file').value = '';
}
$('pick').onclick = e => { if (Object.keys(kept).length) { e.preventDefault(); take(last); } };
$('stop').onclick = () => halt && halt(new Error('Cancelled.'));
$('file').onchange = e => take(e.target.files[0]);
for (const k of ['dragover', 'dragleave', 'drop']) document.addEventListener(k, e => { e.preventDefault(); document.body.classList.toggle('over', k === 'dragover'); if (k === 'drop') take(e.dataTransfer.files[0]); });
async function unpackAll() {      // the page's own files: base64 of gzip of web/build.py's bundle
  if (packed) return packed; const text = $('pack').textContent, step = 1 << 22, parts = [];
  for (let i = 0; i < text.length; i += step) { const s = atob(text.slice(i, i + step)), u = new Uint8Array(s.length); for (let k = 0; k < s.length; k++) u[k] = s.charCodeAt(k); parts.push(u); }
  const b = new Uint8Array(await new Response(new Blob(parts).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer());
  return packed = Object.fromEntries(unpack(b));
}
const NAMES = [[/^start$/, 'Mario, tables'], [/^(world|numbers|cut)/, 'worlds'], [/^song/, 'music'], [/^(effects|noises)/, 'sound effects'], [/^(shapes|pictures)/, 'sprites'], [/^(head2?|hands\d*)$/, "the title's head"], [/^heads$/, 'far Mario'], [/^(scenes|built|finish)/, 'objects'], [/^levels$/, 'collision'], [/^skies$/, 'skies'], [/^(screens|titles|wipes|fonts|talk)$/, 'screens, text'], [/^mario$/, "Mario's poses"], [/^(pack|small)/, 'packing'], [/^rom$/, 'the cartridge']];
const COST = {"scenes2":15.9,"scenes0":17.6,"scenes3":18.3,"scenes7":18.2,"scenes5":18.7,"scenes1":19.2,"scenes4":19.9,"start":4.8,"scenes6":27.2,"world2":14.0,"world3":16.2,"world0":19.4,"world4":17.7,"pictures":17.9,"world5":22.3,"world1":24.1,"built0":7.5,"shapes0":6.7,"world6":18.9,"built1":9.2,"shapes1":6.7,"world7":17.2,"head":16.3,"shapes2":7.7,"shapes3":9.6,"shapes4":10.7,"built2":6.4,"shapes7":11.2,"built3":8.5,"built4":10.0,"shapes6":14.4,"effects0":0.6,"effects1":0.5,"built5":9.1,"effects2":0.6,"effects3":0.4,"effects4":0.5,"built7":7.6,"shapes5":17.5,"effects5":0.6,"effects6":0.6,"effects7":0.6,"shapes":3.4,"numbers":5.9,"noises":4.8,"levels":10.3,"titles":3.7,"cut0":1.5,"cut1":1.4,"song4":5.1,"song3":8.2,"cut2":1.3,"cut3":1.4,"cut4":1.6,"built6":18.5,"cut5":1.4,"cut6":1.2,"skies":15.4,"cut7":1.2,"effects":10.1,"song6":5.3,"song7":6.9,"song8":9.5,"song5":13.4,"heads":23.7,"song25":7.2,"song12":11.7,"song9":17.7,"song10":13.4,"song29":1.8,"song34":1.0,"song17":14.0,"song13":0.4,"song30":2.7,"song28":1.0,"song22":12.1,"song32":3.0,"song33":5.4,"song19":5.1,"song15":11.6,"song14":15.4,"finish":28.4,"song31":3.8,"mario":5.9,"hands4":6.2,"song2":18.7,"hands0":10.4,"hands1":10.3,"song1":0.7,"song21":0.6,"song27":0.4,"song20":0.5,"song23":0.7,"hands2":9.8,"fonts":2.5,"hands3":9.8,"song26":15.0,"small2":3.2,"small1":3.6,"small0":3.7,"wipes":7.2,"small3":2.4,"packmaps":0.5,"packsky":0.4,"talk":5.8,"small4":2.7,"small6":2.4,"small5":2.6,"head2":6.4,"small7":2.4,"screens":11.0,"packpages":0.5,"rom":4.8}, PACE = [[0,0],[0.0,0.05],[0.001,0.1],[0.058,0.15],[0.118,0.2],[0.176,0.25],[0.235,0.3],[0.294,0.35],[0.352,0.4],[0.412,0.45],[0.473,0.5],[0.533,0.55],[0.59,0.6],[0.646,0.65],[0.705,0.7],[0.763,0.75],[0.822,0.8],[0.882,0.85],[0.939,0.9],[0.993,0.95],[1,1]];
const pace = x => { let i = 1; while (i < PACE.length - 1 && PACE[i][0] < x) i++; const [a, b] = PACE[i - 1], [c, d] = PACE[i]; return b + (d - b) * Math.min(1, Math.max(0, (x - a) / (c - a || 1))); };
async function build(rom) {
  const t0 = performance.now(), on = new Map(), total = Object.values(COST).reduce((a, q) => a + q, 0); let url = null, tick = 0, part = 0, most = 0, from = -1, since = 0, ms = 0, cost = 0, gone = null; const stopped = new Promise((_, no) => { gone = no; }); stopped.catch(() => {}); halt = gone;
  for (const n in kept) part += COST[n] / total;
  // how far: the finished jobs by what they cost, the running ones by their time, both made even over a run's time. It never goes back
  const draw = () => {
    let x = part; const now = performance.now(); for (const [n, t] of on) x += COST[n] / total * .95 * Math.min(1, (now - t) / (COST[n] * (cost ? ms / cost : 1000)));
    most = Math.max(most, Math.min(.99, pace(x))); const done = Math.floor(most * 100); $('fill').style.width = Math.round(most * 25) * 4 + '%'; $('track').setAttribute('aria-valuenow', done);
    if (on.size && from < 0) { from = most; since = now; }
    const left = from >= 0 && most - from > .05 ? Math.ceil((now - since) * (1 - most) / (most - from) / 60000) : 0; $('percent').textContent = done + '%' + (left ? ' · ~' + left + ' min left' : '');
    const n = [...on.keys()][0]; if (n) $('now').textContent = (NAMES.find(q => q[0].test(n)) || [0, n])[1];
  };
  $('now').textContent = 'starting'; draw();
  try {
    const p = await unpackAll(), cart = pool(rom), dec = n => undelta(p[n], cart);
    const c = {}; for (const n in p) { const g = /^c\/(\w+)\.wasm$/.exec(n); if (g) c[g[1]] = { js: new TextDecoder().decode(p['c/' + g[1] + '.js']), module: await WebAssembly.compile(dec(n)) }; }
    const accel = c.accel; delete c.accel; const files = [...unpack(dec('tree.bin')), ['/rom.z64', rom]], pyodide = {}, wheels = [], plan = JSON.parse(new TextDecoder().decode(p['plan.json']));
    for (const n in p) if (n.startsWith('py/')) { if (n.endsWith('.whl')) wheels.push(p[n]); else pyodide[n.slice(3)] = p[n]; }
    url = URL.createObjectURL(new Blob([$('workercode').textContent], { type: 'text/javascript' })); tick = setInterval(draw, 500);
    const out = await convert({ workers: many, plan, after: ways(plan), blob: dec('decomp.bin'), done: { ...kept }, stopper: f => { halt = f; stopped.catch(f); }, start: () => ({ kind: 'start', c, accel, wheels, files, pyodide }),
      worker: () => { const w = new Worker(url); return { post: (m, t) => w.postMessage(m, t || []), on: (f, bad) => { w.onmessage = e => f(e.data); w.onerror = e => bad(new Error(e.message || 'a worker stopped')); }, end: () => w.terminate() }; },
      onProgress: (k, x) => { if (k !== 'job') return; if (x.on) on.set(x.name, performance.now()); else { on.delete(x.name); if (x.name !== 'rom') kept[x.name] = x.files; part += COST[x.name] / total; ms += x.ms; cost += COST[x.name]; log(x.name + ' ' + (x.ms / 1000).toFixed(1) + ' s'); } } });
    const s = await hex(out); window.result = { sha: s, ms: performance.now() - t0 }; if (s !== WANT.out) throw new Error('the result is not RC0 (' + s + ')');
    const a = $('save'); if (a.href) URL.revokeObjectURL(a.href); a.href = URL.createObjectURL(new Blob([out], { type: 'application/octet-stream' })); a.download = 'sm64-sa1-RC0.sfc';
  } finally { clearInterval(tick); halt = null; if (url) URL.revokeObjectURL(url); }
}
window.addEventListener('beforeunload', e => { if (busy) e.preventDefault(); });
