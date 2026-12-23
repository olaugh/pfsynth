// The piano and strings engine on its own: level, cost, and that nothing is broken. node tools/rock_orch_test.mjs [dir with orch.wasm] [out dir]
import fs from 'fs'; const DIR = process.argv[2] || 'docs/riffs', OUT = process.argv[3], SR = 48000, CH = 4800;
const mod = new WebAssembly.Module(fs.readFileSync(DIR + '/orch.wasm')), s = new Proxy({}, { get: () => () => 0 }), FILES = ['violin', 'violin', 'viola', 'cello', 'doublebass'];
const { body } = await import('../src/rock/web/perform.js');
export function run(role, line, notes, wah, dur) {
  const x = new WebAssembly.Instance(mod, { env: s, wasi_snapshot_preview1: s }).exports; x._initialize(); x.rk_init(role, line);
  if (role === 4) { const b = fs.readFileSync(`${DIR}/bodies/${FILES[line]}.wav`), h = body(b.buffer.slice(b.byteOffset, b.byteOffset + b.length), SR); new Float32Array(x.memory.buffer, x.rk_body(), h.length).set(h); x.rk_body_set(h.length); }
  const f = notes.flat(); new Float64Array(x.memory.buffer, x.rk_notes(f.length), f.length).set(f); if (wah.length) new Float64Array(x.memory.buffer, x.rk_wah(wah.length / 2), wah.length).set(wah); else x.rk_wah(0); x.rk_load(notes.length, dur);
  const n = Math.ceil(dur * SR / CH), L = new Float32Array(n * CH), R = new Float32Array(n * CH), t0 = performance.now(); for (let i = 0; i < n; i++) { x.rk_drums(CH); L.set(new Float32Array(x.memory.buffer, x.rk_l(), CH), i * CH); R.set(new Float32Array(x.memory.buffer, x.rk_r(), CH), i * CH); }
  const cpu = (performance.now() - t0) / 1000 / dur; let e = 0, pk = 0, bad = 0; for (let i = 0; i < L.length; i++) { const a = L[i], b = R[i]; if (!Number.isFinite(a + b)) bad++; e += a * a + b * b; pk = Math.max(pk, Math.abs(a), Math.abs(b)); } return { L, R, cpu, rms: 10 * Math.log10(e / L.length), pk, bad };
}
const show = (n, r) => console.log(n.padEnd(30), `rms ${r.rms.toFixed(1)} dB  peak ${r.pk.toFixed(3)}  cost ${(100 * r.cpu).toFixed(0)} %  bad ${r.bad}`);
const chords = [[40, 52, 59, 64, 67, 71], [38, 50, 57, 62, 66, 69], [36, 48, 55, 60, 64, 67], [35, 47, 54, 59, 63, 66]]; const pn = []; for (let b = 0; b < 4; b++) for (let k = 0; k < 4; k++) for (const m of chords[b]) pn.push([b * 2 + k * .5 + .02, b * 2 + k * .5 + .48, 0, m, 90, 0]);
show('piano, 6 voices', run(3, 0, pn, [0, 1, 2, 0, 2.08, 1, 4, 0, 4.08, 1, 6, 0, 6.08, 1], 9));
const top = [76, 71, 67, 52, 40]; for (let l = 0; l < 5; l++) for (const N of [1, 3, 6]) { const q = []; for (let b = 0; b < 4; b++) for (let k = 0; k < N; k++) q.push([b * 2 + .02 + .011 * k, b * 2 + 1.95 + .008 * k, k, top[l] - [0, 2, 4, 5][b], 95, 0]); show(FILES[l] + ' x' + N, run(4, l, q, [], 9)); }
