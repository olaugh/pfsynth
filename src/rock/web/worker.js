// worker.js - one player in a worker of their own: strings (or drums) and amp, or the piano, or one line of the string section or the choir, or another of the orchestra's parts, rendered a little ahead of the playhead.
let x = null, role = 0, out = null, st = null, busy = false; const CH = 4800, SR = 48000, AHEAD = 3 * SR, KEEP = 80; let spent = 0, made = 0;
const mem = (p, n) => new Float32Array(x.memory.buffer, p, n);
function load(m) { const f = m.notes.flat(), p = x.rk_notes(f.length || 1); new Float64Array(x.memory.buffer, p, f.length).set(f); if (m.curves.length) { const c = x.rk_curves(m.curves.length); new Float64Array(x.memory.buffer, c, m.curves.length).set(m.curves); } if (m.wah && m.wah.length) { const w = x.rk_wah(m.wah.length / 2); new Float64Array(x.memory.buffer, w, m.wah.length).set(m.wah); } else x.rk_wah(0); x.rk_load(m.notes.length, m.dur); }
const sets = (o) => { for (const k in o) x.rk_set(+k, o[k]); x.rk_apply(); };
const tune = (f) => { const s = st.scenes; if (!s || !s.length) return; let k = 0; while (k < s.length - 1 && s[k + 1][0] <= f) k++; if (k !== st.k) { st.k = k; sets(s[k][1]); } };       // the riff's own sound
function run(f, d, fresh) {       // CH frames of strings (played now, or already in d) through the amp, changing the sound where a riff does
  const a = new Float32Array(CH), cuts = [0, ...(st.scenes || []).map((s) => s[0] - f).filter((c) => c > 0 && c < CH), CH];
  for (let i = 0; i < cuts.length - 1; i++) {
    const u = cuts[i], n = cuts[i + 1] - u, k = st.k, FADE = Math.min(960, n); tune(f + u); const turn = k !== undefined && k !== st.k && st.k >= 0 && k >= 0; if (fresh) d.set(mem(x.rk_dry(n), n), u); let old = null;
    if (turn) { sets(st.scenes[k][1]); mem(x.rk_buf(), n).set(d.subarray(u, u + n)); x.rk_at(f + u); old = mem(x.rk_amp(FADE), FADE).slice(); sets(st.scenes[st.k][1]); }       // the old sound fades out under the new one
    if (!fresh || turn) mem(x.rk_buf(), n).set(d.subarray(u, u + n)); x.rk_at(f + u); a.set(mem(x.rk_amp(n), n), u); if (old) for (let j = 0; j < FADE; j++) { const g = .5 - .5 * Math.cos(Math.PI * j / FADE); a[u + j] = old[j] * (1 - g) + a[u + j] * g; }
  } return a;
}
// the pedal (steps) or a swell (joined) from t on, with its value at t
function later(w, t) { const o = []; for (let i = 0; i < w.length; i += 2) { if (w[i] >= t) o.push(w[i] - t, w[i + 1]); else if (i + 2 >= w.length || w[i + 2] >= t) o.push(0, (role === 4 || role === 6) && i + 2 < w.length ? w[i + 1] + (w[i + 3] - w[i + 1]) * (t - w[i]) / Math.max(1e-6, w[i + 2] - w[i]) : w[i + 1]); } return o; }
function chunk() {       // -> {l, r} of CH frames at st.f
  if (role >= 2) { x.rk_drums(CH); return [mem(x.rk_l(), CH).slice(), mem(x.rk_r(), CH).slice()]; }
  const d = new Float32Array(CH), a = run(st.f, d, true); st.dry.push([st.f, d]); if (st.dry.length > KEEP) st.dry.shift(); return [a];
}
const send = (f, a, re) => { if (st.port) st.port.postMessage({ part: st.id, take: st.take, gen: st.gen, f, a, re }, a.map((v) => v.buffer)); };
function pump() {
  busy = false; if (!st || !st.on) return; const t0 = performance.now();
  while (st.f < st.head + (st.ahead || AHEAD) && st.f < st.end && performance.now() - t0 < 60) { const f = st.f, t1 = performance.now(), a = chunk(); spent += performance.now() - t1; made += 1000 * CH / SR; if (made > 900) { postMessage({ t: 'cpu', v: spent / made }); spent = made = 0; } st.f += CH; if (f >= st.from) send(f, a, st.first); st.first = false; }
  if (st.f < st.end && st.f < st.head + (st.ahead || AHEAD)) go(); else if (st.f >= st.end && !st.told) { st.told = true; send(st.end, [], false); }
}
const mc = new MessageChannel(); mc.port1.onmessage = pump; const go = () => { if (!busy) { busy = true; mc.port2.postMessage(0); } };
onmessage = async ({ data: m }) => {
  if (m.t === 'init') { const s = new Proxy({}, { get: () => () => 0 }); x = (await WebAssembly.instantiate(m.module, { env: s, wasi_snapshot_preview1: s })).exports; x._initialize(); role = m.role; x.rk_init(role, m.seed); if (m.ir) { mem(x.rk_body(), m.ir.length).set(m.ir); x.rk_body_set(m.ir.length); } out = m.port; if (out) out.onmessage = ({ data: q }) => { if (st && q.gen === st.gen) { st.head = q.head; st.at = performance.now(); go(); } }; postMessage({ t: 'ready' }); return; }
  if (m.t === 'play') {      // frames from m.from on; the strings start a second earlier so that what rings is ringing
    st = { ...m, port: out, on: true, dry: [], first: true, told: false }; sets(m.sets); const pre = Math.min(m.from, Math.ceil((m.pre || 1) * SR / CH) * CH); st.f = m.from - pre; tune(st.f); const t = st.f / SR;
    load({ notes: m.notes.filter((n) => n[0] >= t || (role > 2 && n[1] > t + .1)).map((n) => { const q = n.slice(); q[0] = Math.max(0, q[0] - t); if (role !== 2) q[1] -= t; return q; }), curves: m.curves, wah: role > 2 && t > 0 ? later(m.wah, t) : m.wah, dur: m.end / SR - t + 3 }); go(); return;
  }
  if (m.t === 'stop') { if (st) st.on = false; return; }
  if (m.t === 'tone') {      // a knob moved: the strings already played go through the amp again, from just after the playhead
    sets(m.sets); if (!st || !st.on || role >= 2) return; st.scenes = m.scenes; st.k = -1; tune(st.f); const f0 = st.head + (st.at ? Math.min(.4, (performance.now() - st.at) / 1000) * SR : 0) + 7200, i = st.dry.findIndex(([f]) => f + CH > f0); if (i < 0) return;
    for (let k = Math.max(0, i - 3); k < st.dry.length; k++) { const [f, d] = st.dry[k]; const a = [run(f, d, false)]; if (k >= i && f >= st.from) send(f, a, k === i); } return;
  }
  if (m.t === 'all') {       // export: everything, once
    sets(m.sets); st = { scenes: m.scenes, dry: [], f: 0 }; tune(0); load(m); const n = Math.ceil(m.end / CH) * CH, a = [new Float32Array(n)]; if (role >= 2) a.push(new Float32Array(n));
    for (let f = 0; f < n; f += CH) { const c = chunk(); c.forEach((v, i) => a[i].set(v, f)); st.dry.length = 0; st.f += CH; if (f % (CH * 20) === 0) postMessage({ t: 'at', v: f / n }); } st = null; postMessage({ t: 'all', a }, a.map((v) => v.buffer));
  }
};
