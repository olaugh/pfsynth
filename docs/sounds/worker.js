// Renders pfsynth's instruments in a Web Worker: an example phrase, or one note from the keyboard. Nothing here is a recording.
import { EXAMPLES, PATCHES } from './examples.js';
const KIND = { piano: 0, guitar: 1, bass: 1, violin: 2, viola: 3, cello: 4, doublebass: 5 }, NOTE = 48, BEND = 16;
const TUNING = { guitar: [64, 59, 55, 50, 45, 40], bass: [43, 38, 33, 28], doublebass: [43, 38, 33, 28], violin: [76, 69, 62, 55], viola: [69, 62, 55, 48], cello: [57, 50, 43, 36] };
let ex = null; const bodies = {}, gains = {};
async function get(url) { const r = await fetch(url); if (!r.ok) throw new Error(`could not load ${url} (${r.status})`); return r.arrayBuffer(); }
async function engine() {
  if (ex) return ex; const wasi = new Proxy({}, { get: () => () => 0 });
  const { instance } = await WebAssembly.instantiate(await get('../pfi.wasm'), { wasi_snapshot_preview1: wasi });
  ex = instance.exports; ex._initialize?.(); return ex;
}
const cstr = (p) => { const u = new Uint8Array(ex.memory.buffer); let s = ''; while (u[p]) s += String.fromCharCode(u[p++]); return s; };
async function body(id, sr) {                            // the 44.1 kHz response at the sample rate in use
  const at = id + '@' + sr; if (bodies[at]) return bodies[at]; const b = await get(`bodies/${id}.wav`), d = new DataView(b); let o = 12, x = null, f = 3;
  while (o < d.byteLength) { const t = d.getUint32(o), n = d.getUint32(o + 4, true); if (t === 0x666d7420) f = d.getUint16(o + 8, true); if (t === 0x64617461) x = f === 3 ? new Float32Array(b.slice(o + 8, o + 8 + n)) : Float32Array.from(new Int16Array(b.slice(o + 8, o + 8 + n)), (v) => v / 32768); o += 8 + n + (n & 1); }
  let e = 0; for (const v of x) e += v * v; e = 1 / Math.sqrt(e || 1); return (bodies[at] = resample(x.map((v) => v * e), 44100, sr));
}
function resample(x, from, to) {                         // windowed sinc, keeping the filter's gain (a response is per sample, hence from / to)
  if (from === to) return x; const c = Math.min(1, to / from), H = Math.ceil(32 / c), n = Math.ceil((x.length + 2 * H) * to / from), y = new Float32Array(n);   // starts H samples (about 1 ms) early: the kernel rings before the first sample
  for (let i = 0; i < n; i++) { const t = i * from / to - H, a = Math.max(0, Math.ceil(t - H)), b = Math.min(x.length - 1, Math.floor(t + H)); let s = 0; for (let j = a; j <= b; j++) { const d = (t - j) * c, w = .5 + .5 * Math.cos(Math.PI * (t - j) / H); s += x[j] * w * (Math.abs(d) < 1e-9 ? 1 : Math.sin(Math.PI * d) / (Math.PI * d)); } y[i] = s * c * from / to; }
  return y;
}
async function renderPart(part, sr, duration) {          // -> mono
  await engine(); if (ex.pfiw_init(KIND[part.instrument], sr)) throw new Error('the instrument did not start');
  const patch = { ...(PATCHES[part.patch] || {}), ...part.params }, names = {}; for (let i = 0; i < ex.pfiw_param_count(); i++) names[cstr(ex.pfiw_param_name(i))] = i;
  for (const [k, v] of Object.entries(patch)) if (k !== 'body') { if (!(k in names)) throw new Error('no parameter ' + k); ex.pfiw_set(names[k], v); }
  const dv = new DataView(ex.memory.buffer), base = ex.pfiw_notes(), bb = ex.pfiw_bends(); let nb = 0;
  part.notes.forEach((x, k) => {
    const o = base + NOTE * k, first = nb;
    for (const [t, s] of x.bends || []) { if (nb >= ex.pfiw_max_bends()) break; const q = bb + BEND * nb++; dv.setFloat64(q, t, true); dv.setFloat32(q + 8, s, true); dv.setInt32(q + 12, 0, true); }
    dv.setFloat64(o, x.start, true); dv.setFloat64(o + 8, x.end, true); dv.setFloat32(o + 16, x.pitch, true); dv.setFloat32(o + 20, x.velocity, true); dv.setFloat32(o + 24, x.art_param || 0, true); dv.setFloat32(o + 28, x.slide_to || 0, true);
    dv.setInt32(o + 32, first, true); dv.setInt32(o + 36, nb - first, true); dv.setInt8(o + 40, x.string ?? -1); dv.setInt8(o + 41, x.fret ?? -1); dv.setInt8(o + 42, -1); dv.setUint8(o + 43, x.articulation || 0); dv.setInt32(o + 44, x.flags || 0, true);
  });
  const ctl = part.controls || [], cb = ex.pfiw_controls(); ctl.forEach(([t, v, kind], k) => { const q = cb + 16 * k; dv.setFloat64(q, t, true); dv.setFloat32(q + 8, v, true); dv.setInt32(q + 12, kind, true); });
  const tu = TUNING[part.instrument]; tu.forEach((v, k) => dv.setInt8(ex.pfiw_tuning() + k, v));
  if (ex.pfiw_load(part.notes.length, ctl.length, nb, tu.length, duration)) throw new Error('the phrase did not load');
  const n = Math.ceil(duration * sr); let y = new Float32Array(n);
  for (let i = 0; i < n; i += 4096) { const m = Math.min(4096, n - i); ex.pfiw_render(m); const l = new Float32Array(ex.memory.buffer, ex.pfiw_left(), m), r = new Float32Array(ex.memory.buffer, ex.pfiw_right(), m); for (let k = 0; k < m; k++) y[i + k] = (l[k] + r[k]) / 2; }
  if (patch.body) y = convolve(y, await body(patch.body, sr)).subarray(0, n);
  return y;
}
const level = (y) => { let e = 0, k = 0; for (const v of y) if (Math.abs(v) > 1e-5) { e += v * v; k++; } return .1 / Math.sqrt(e / Math.max(1, k) || 1); };
async function example(id, sr) {
  const s = EXAMPLES[id], n = Math.ceil(s.duration * sr), L = new Float32Array(n), R = new Float32Array(n);
  for (const p of s.parts) { const y = await renderPart(p, sr, s.duration), g = level(y) * 10 ** (p.mix.gain_db / 20) * Math.SQRT2, th = (p.mix.pan + 1) * Math.PI / 4; for (let i = 0; i < n; i++) { L[i] += y[i] * g * Math.cos(th); R[i] += y[i] * g * Math.sin(th); } }
  if (s.room !== 0) room(L, R, sr, s.room ?? .12);
  let e = 0, pk = 1e-9; for (let i = 0; i < n; i++) { e += L[i] * L[i] + R[i] * R[i]; pk = Math.max(pk, Math.abs(L[i]), Math.abs(R[i])); }
  const g = Math.min(.12 / Math.sqrt(e / 2 / n), .89 / pk); for (let i = 0; i < n; i++) { L[i] *= g; R[i] *= g; } return [L, R];
}
async function key(id, pitch, sr) {                      // one note, played the way the example plays (its first part, first note)
  const p = EXAMPLES[id].parts.at(-1), a = p.notes[0], bowed = !['guitar', 'bass'].includes(p.instrument) && a.articulation !== 8, len = bowed ? 1.4 : 1.8;
  const one = (q) => renderPart({ ...p, controls: [], notes: [{ start: .01, end: len, pitch: q, velocity: 96, string: -1, fret: -1, articulation: [8, 22].includes(a.articulation) ? a.articulation : 0 }] }, sr, len + .6);
  if (!gains[id]) { const t = TUNING[p.instrument], y = await one(t[t.length - 2] + 7); let pk = 1e-9; for (const v of y) pk = Math.max(pk, Math.abs(v)); gains[id] = Math.min(.5 / pk, level(y) * 1.4); }
  const y = await one(pitch), L = new Float32Array(y.length), R = new Float32Array(y.length); for (let i = 0; i < y.length; i++) L[i] = R[i] = Math.max(-.95, Math.min(.95, y[i] * gains[id])); return [L, R];
}
let chain = Promise.resolve();
self.onmessage = ({ data: m }) => { chain = chain.then(async () => { try { const t0 = performance.now(), [L, R] = m.pitch ? await key(m.id, m.pitch, m.sr) : await example(m.id, m.sr); self.postMessage({ n: m.n, L, R, sr: m.sr, ms: performance.now() - t0 }, [L.buffer, R.buffer]); } catch (e) { self.postMessage({ n: m.n, error: e.message }); } }); };

function fft(re, im, inv) {                     // in place, radix 2
  const n = re.length;
  for (let i = 1, j = 0; i < n; i++) { let bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; } }
  for (let len = 2; len <= n; len <<= 1) {
    const a = (2 * Math.PI / len) * (inv ? 1 : -1), wr = Math.cos(a), wi = Math.sin(a);
    for (let i = 0; i < n; i += len) { let cr = 1, ci = 0; for (let k = 0; k < len / 2; k++) { const ur = re[i + k], ui = im[i + k], vr = re[i + k + len / 2] * cr - im[i + k + len / 2] * ci, vi = re[i + k + len / 2] * ci + im[i + k + len / 2] * cr; re[i + k] = ur + vr; im[i + k] = ui + vi; re[i + k + len / 2] = ur - vr; im[i + k + len / 2] = ui - vi; const t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t; } }
  }
  if (inv) for (let i = 0; i < n; i++) { re[i] /= n; im[i] /= n; }
}
function convolve(x, h) {                       // overlap-add
  let N = 1; while (N < 2 * h.length) N <<= 1; const B = N - h.length + 1;
  const hr = new Float64Array(N), hi = new Float64Array(N); hr.set(h); fft(hr, hi, false);
  const y = new Float32Array(x.length + h.length);
  for (let o = 0; o < x.length; o += B) {
    const re = new Float64Array(N), im = new Float64Array(N); re.set(x.subarray(o, Math.min(x.length, o + B)));
    fft(re, im, false);
    for (let k = 0; k < N; k++) { const a = re[k] * hr[k] - im[k] * hi[k], b = re[k] * hi[k] + im[k] * hr[k]; re[k] = a; im[k] = b; }
    fft(re, im, true);
    for (let k = 0; k < N && o + k < y.length; k++) y[o + k] += re[k];
  }
  return y;
}

// A small Freeverb-style room (8 damped combs and 4 allpasses a side).
function room(L, R, sr, wet = 0.12, size = 0.82, damp = 0.25) {
  const s = sr / 44100; const combs = [1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617], aps = [556, 441, 341, 225];
  const side = (spread) => ({ c: combs.map((d) => ({ b: new Float32Array(Math.round((d + spread) * s)), i: 0, f: 0 })), a: aps.map((d) => ({ b: new Float32Array(Math.round((d + spread) * s)), i: 0 })) });
  const sides = [side(0), side(23)]; const out = [new Float32Array(L.length), new Float32Array(L.length)];
  for (let n = 0; n < L.length; n++) {
    const x = (L[n] + R[n]) * 0.015;
    sides.forEach((sd, k) => {
      let y = 0;
      for (const c of sd.c) { const o = c.b[c.i]; c.f = o * (1 - damp) + c.f * damp; c.b[c.i] = x + c.f * size; c.i = (c.i + 1) % c.b.length; y += o; }
      for (const a of sd.a) { const o = a.b[a.i]; const v = -y + o; a.b[a.i] = y + o * 0.5; a.i = (a.i + 1) % a.b.length; y = v; }
      out[k][n] = y;
    });
  }
  for (let n = 0; n < L.length; n++) { L[n] = L[n] + out[0][n] * wet * 3; R[n] = R[n] + out[1][n] * wet * 3; }
}

